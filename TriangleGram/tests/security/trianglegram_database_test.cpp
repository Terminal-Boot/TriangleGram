#include "trianglegram/data/trianglegram_database.h"
#include "trianglegram/libs/sqlite/sqlite3.h"
#include "base/openssl_help.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <cstdio>
#include <stdexcept>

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
	Check(argc == 2 && QDir::setCurrent(QString::fromLocal8Bit(argv[1])));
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
