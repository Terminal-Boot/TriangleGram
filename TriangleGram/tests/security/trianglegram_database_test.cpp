#include "trianglegram/data/trianglegram_database.h"
#include "trianglegram/libs/sqlite/sqlite3.h"
#include "base/openssl_help.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <cstdio>
#include <stdexcept>
#include <set>

namespace base {
void LogWriteMain(const QString &) {}
namespace assertion {
void log(const char *message, const char *, int) {
	fprintf(stderr, "%s\n", message);
	std::abort();
}
}
}

namespace {

void Check(bool valid) {
	if (!valid) {
		throw std::runtime_error("TriangleGram database regression failed.");
	}
}

QByteArray Read(const QString &path) {
	auto file = QFile(path);
	Check(file.open(QIODevice::ReadOnly));
	return file.readAll();
}

}

int main(int argc, char *argv[]) {
	auto application = QCoreApplication(argc, argv);
	Check((argc == 2 || argc == 3) && QDir::setCurrent(QString::fromLocal8Bit(argv[1])));
	if (argc == 3) {
		const auto master = QByteArray(256, 'd');
		Check(TriangleGramDatabase::initialize(bytes::make_span(master)));
		const auto mode = QByteArray(argv[2]);
		if (mode == "write") {
			for (auto i = 1; i <= 260; ++i) {
				auto row = DeletedMessage{};
				row.userId = 321;
				row.dialogId = 654;
				row.messageId = i;
				row.topicId = i % 2 ? 7 : 8;
				row.text = "PRIVATE_DELETED_PERSISTENCE_TEST";
				row.documentType = -1;
				row.documentSerialized = {'m', 'e', 'd', 'i', 'a', '\0', char(0xff)};
				TriangleGramDatabase::addDeletedMessage(row);
				TriangleGramDatabase::addDeletedMessage(row);
			}
			auto other = DeletedMessage{};
			other.userId = 999;
			other.dialogId = 654;
			other.messageId = 260;
			other.text = "OTHER_ACCOUNT";
			TriangleGramDatabase::addDeletedMessage(other);
		} else if (mode == "read") {
			auto seen = std::set<int>();
			auto cursor = ID(0);
			for (;;) {
				const auto page = TriangleGramDatabase::getDeletedMessages(321, 654, 0, 0, cursor, 128);
				if (page.empty()) {
					break;
				}
				Check(page.size() <= 128);
				for (const auto &row : page) {
					Check(row.userId == 321 && row.dialogId == 654);
					Check(row.text == "PRIVATE_DELETED_PERSISTENCE_TEST");
					Check(row.documentType == -1);
					Check(row.documentSerialized == std::vector<char>({'m', 'e', 'd', 'i', 'a', '\0', char(0xff)}));
					Check(seen.insert(row.messageId).second);
					Check(cursor == 0 || row.messageId < cursor);
				}
				cursor = page.back().messageId;
			}
			Check(seen.size() == 260);
			Check(TriangleGramDatabase::getDeletedMessages(999, 654, 0, 0, 0, 128).size() == 1);
			Check(TriangleGramDatabase::getDeletedMessages(321, 777, 0, 0, 0, 128).empty());
			const auto slice = TriangleGramDatabase::getDeletedMessages(321, 654, 0, 100, 110, 128);
			Check(slice.size() == 9 && slice.front().messageId == 109 && slice.back().messageId == 101);
			Check(!Read("tdata/ayudata.db").contains("PRIVATE_DELETED_PERSISTENCE_TEST"));
		} else if (mode == "clear") {
			TriangleGramDatabase::clearDeletedMessages(321, 654, 7);
		} else if (mode == "cleared") {
			Check(!TriangleGramDatabase::hasDeletedMessages(321, 654, 7));
			Check(TriangleGramDatabase::hasDeletedMessages(321, 654, 8));
			Check(TriangleGramDatabase::hasDeletedMessages(999, 654, 0));
			TriangleGramDatabase::removeDeletedMessage(321, 654, 260);
			Check(TriangleGramDatabase::getDeletedMessages(321, 654, 0, 259, 261, 128).empty());
			TriangleGramDatabase::clearDeletedMessages(321, 654, 0);
		} else if (mode == "empty") {
			Check(!TriangleGramDatabase::hasDeletedMessages(321, 654, 0));
			Check(TriangleGramDatabase::hasDeletedMessages(999, 654, 0));
		} else {
			Check(false);
		}
		TriangleGramDatabase::shutdown();
		puts("PASS deleted archive separate process");
		return 0;
	}
	auto master = QByteArray(256, 'a');
	auto other = QByteArray(256, 'b');
	Check(TriangleGramDatabase::getCount() == 0);
	Check(!QFile::exists("tdata/ayudata.db"));
	Check(TriangleGramDatabase::initialize(bytes::make_span(master)));
	auto message = DeletedMessage{};
	message.userId = 123;
	message.dialogId = 456;
	message.messageId = 789;
	message.text = "PRIVATE_TEST_SENTINEL";
	TriangleGramDatabase::addDeletedMessage(message);
	auto filter = RegexFilter{};
	filter.id = {'a', 'b', 'c'};
	filter.text = "PRIVATE_TEST_SENTINEL";
	Check(filter.toJson().value("id").toString() == "abc");
	TriangleGramDatabase::addRegexFilter(filter);
	Check(TriangleGramDatabase::hasDeletedMessages(123, 456, 0));
	Check(TriangleGramDatabase::getAllRegexFilters().size() == 1);
	Check(TriangleGramDatabase::initialize(bytes::make_span(master)));
	TriangleGramDatabase::shutdown();
	const auto encrypted = Read("tdata/ayudata.db");
	Check(!encrypted.startsWith("SQLite format 3"));
	Check(!encrypted.contains("PRIVATE_TEST_SENTINEL"));
	Check(!TriangleGramDatabase::initialize(bytes::make_span(other)));
	Check(encrypted == Read("tdata/ayudata.db"));
	Check(TriangleGramDatabase::getAllRegexFilters().empty());
	Check(TriangleGramDatabase::initialize(bytes::make_span(master)));
	Check(TriangleGramDatabase::hasDeletedMessages(123, 456, 0));
	Check(TriangleGramDatabase::getAllRegexFilters().size() == 1);
	TriangleGramDatabase::shutdown();
	{
		auto key = openssl::HmacSha256(bytes::make_span(master),
			bytes::make_span(QByteArray("TriangleGram/AyuDatabase/v1")));
		auto db = static_cast<sqlite3*>(nullptr);
		Check(sqlite3_open("tdata/ayudata.db", &db) == SQLITE_OK);
		Check(sqlite3_key(db, key.data(), key.size()) == SQLITE_OK);
		Check(sqlite3_exec(db, "UPDATE SchemaVersion SET version=0;", nullptr, nullptr, nullptr) == SQLITE_OK);
		sqlite3_close(db);
		OPENSSL_cleanse(key.data(), key.size());
	}
	Check(TriangleGramDatabase::initialize(bytes::make_span(master)));
	Check(TriangleGramDatabase::getAllRegexFilters().size() == 1);
	Check(TriangleGramDatabase::retireForReset());
	Check(TriangleGramDatabase::initialize(bytes::make_span(other)));
	Check(TriangleGramDatabase::getAllRegexFilters().empty());
	Check(!TriangleGramDatabase::hasDeletedMessages(123, 456, 0));
	TriangleGramDatabase::shutdown();
	Check(QDir("tdata").entryList({"ayudata_reset_*.db"}).size() == 1);
	Check(TriangleGramDatabase::initialize(bytes::make_span(other)));
	TriangleGramDatabase::shutdown();
	puts("PASS actual Ayu database: locked access, encrypted persistence, wrong master, schema migration and reset isolation");
}
