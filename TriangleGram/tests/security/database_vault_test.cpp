#include "trianglegram/data/database_vault.h"
#include "trianglegram/libs/sqlite/sqlite3.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <stdexcept>

namespace {

QByteArray Text(sqlite3_stmt *statement, int column) {
	return QByteArray(reinterpret_cast<const char*>(sqlite3_column_text(statement, column)),
		sqlite3_column_bytes(statement, column));
}

void Snapshot(sqlite3 *db) {
	auto schema = static_cast<sqlite3_stmt*>(nullptr);
	if (sqlite3_prepare_v2(db, "SELECT name,sql FROM sqlite_master WHERE type='table' ORDER BY name", -1, &schema, nullptr) != SQLITE_OK) {
		throw std::runtime_error("Cannot read schema.");
	}
	auto tables = QJsonArray();
	while (sqlite3_step(schema) == SQLITE_ROW) {
		const auto name = Text(schema, 0);
		auto quoted = name;
		quoted.replace('"', "\"\"");
		const auto sql = "SELECT * FROM \"" + quoted + '"';
		auto query = static_cast<sqlite3_stmt*>(nullptr);
		if (sqlite3_prepare_v2(db, sql.constData(), -1, &query, nullptr) != SQLITE_OK) {
			throw std::runtime_error("Cannot read table.");
		}
		auto rows = QJsonArray();
		while (sqlite3_step(query) == SQLITE_ROW) {
			auto row = QJsonArray();
			for (auto i = 0; i != sqlite3_column_count(query); ++i) {
				const auto type = sqlite3_column_type(query, i);
				auto value = QByteArray();
				if (type == SQLITE_INTEGER) {
					value = QByteArray::number(sqlite3_column_int64(query, i));
				} else if (type == SQLITE_FLOAT) {
					const auto number = sqlite3_column_double(query, i);
					value = QByteArray(reinterpret_cast<const char*>(&number), sizeof(number)).toHex();
				} else if (type == SQLITE_TEXT || type == SQLITE_BLOB) {
					value = QByteArray(reinterpret_cast<const char*>(sqlite3_column_blob(query, i)), sqlite3_column_bytes(query, i)).toHex();
				}
				row.push_back(QJsonArray{type, QString::fromLatin1(value)});
			}
			rows.push_back(row);
		}
		sqlite3_finalize(query);
		tables.push_back(QJsonObject{{"name", QString::fromUtf8(name)},
			{"sql", QString::fromUtf8(Text(schema, 1))}, {"rows", rows}});
	}
	sqlite3_finalize(schema);
	const auto pragma = [&](const char *sql) {
		auto query = static_cast<sqlite3_stmt*>(nullptr);
		if (sqlite3_prepare_v2(db, sql, -1, &query, nullptr) != SQLITE_OK
			|| sqlite3_step(query) != SQLITE_ROW) {
			throw std::runtime_error("Cannot read database metadata.");
		}
		const auto value = sqlite3_column_int(query, 0);
		sqlite3_finalize(query);
		return value;
	};
	const auto result = QJsonObject{{"tables", tables},
		{"user_version", pragma("PRAGMA user_version")},
		{"application_id", pragma("PRAGMA application_id")}};
	fputs(QJsonDocument(result).toJson(QJsonDocument::Compact).constData(), stdout);
}

}

int main(int argc, char *argv[]) {
	auto application = QCoreApplication(argc, argv);
	if (argc != 4) {
		return 2;
	}
	try {
		auto vault = TriangleGramDatabase::DatabaseVault(QByteArray(32, argv[2][0]));
		vault.prepare(QString::fromLocal8Bit(argv[1]), QByteArray(argv[3]) == "verify");
		auto db = static_cast<sqlite3*>(nullptr);
		if (sqlite3_open(QDir(QString::fromLocal8Bit(argv[1])).filePath("ayudata.db").toUtf8().constData(), &db) != SQLITE_OK) {
			return 3;
		}
		try {
			vault.open(db);
			const auto mode = QByteArray(argv[3]);
			if (mode == "snapshot") {
				Snapshot(db);
			} else if (mode == "write" || mode == "wal") {
				if (mode == "wal" && sqlite3_exec(db, "PRAGMA journal_mode=WAL;", nullptr, nullptr, nullptr) != SQLITE_OK) {
					throw std::runtime_error("Cannot enable WAL.");
				}
			if (sqlite3_exec(db, "CREATE TABLE IF NOT EXISTS VaultTest(value TEXT); INSERT INTO VaultTest VALUES('PRIVATE_TEST_SENTINEL');", nullptr, nullptr, nullptr) != SQLITE_OK) {
				throw std::runtime_error("Test write failed.");
			}
				if (mode == "wal") {
					std::_Exit(0);
				}
			}
		} catch (...) {
			sqlite3_close(db);
			throw;
		}
		sqlite3_close(db);
		return 0;
	} catch (const std::exception &error) {
		fprintf(stderr, "%s\n", error.what());
		return 1;
	}
}
