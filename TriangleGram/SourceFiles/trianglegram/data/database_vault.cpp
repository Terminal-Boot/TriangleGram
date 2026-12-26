#include "trianglegram/data/database_vault.h"

#include "trianglegram/libs/sqlite/sqlite3.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QLockFile>
#include <QtCore/QSaveFile>
#include <QtCore/QUrl>
#include <QtCore/QtEndian>
#include <openssl/crypto.h>
#include <openssl/hmac.h>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>
#ifdef Q_OS_WIN
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace TriangleGramDatabase {
namespace {

using Connection = std::unique_ptr<sqlite3, decltype(&sqlite3_close)>;
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

void Check(bool condition) {
	if (!condition) {
		throw std::runtime_error("Encrypted database verification failed.");
	}
}

void Execute(sqlite3 *db, const char *sql) {
	Check(sqlite3_exec(db, sql, nullptr, nullptr, nullptr) == SQLITE_OK);
}

Statement Prepare(sqlite3 *db, const QByteArray &sql) {
	auto raw = static_cast<sqlite3_stmt*>(nullptr);
	const auto result = sqlite3_prepare_v2(db, sql.constData(), sql.size(), &raw, nullptr);
	auto statement = Statement(raw, &sqlite3_finalize);
	Check(result == SQLITE_OK);
	return statement;
}

QByteArray Text(sqlite3_stmt *statement, int column = 0) {
	const auto text = reinterpret_cast<const char*>(sqlite3_column_text(statement, column));
	return QByteArray(text, sqlite3_column_bytes(statement, column));
}

QByteArray Scalar(sqlite3 *db, const char *sql) {
	auto statement = Prepare(db, sql);
	Check(sqlite3_step(statement.get()) == SQLITE_ROW);
	return Text(statement.get());
}

Connection Connect(const QString &path, bool readOnly) {
	auto raw = static_cast<sqlite3*>(nullptr);
	const auto result = sqlite3_open_v2(path.toUtf8().constData(), &raw,
		(readOnly ? SQLITE_OPEN_READONLY : SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE)
			| SQLITE_OPEN_FULLMUTEX | SQLITE_OPEN_URI, nullptr);
	auto connection = Connection(raw, &sqlite3_close);
	Check(result == SQLITE_OK);
	sqlite3_busy_timeout(raw, 5000);
	Execute(raw, "PRAGMA temp_store=MEMORY; PRAGMA cipher_memory_security=ON;");
	return connection;
}

void Integrity(sqlite3 *db, bool encrypted) {
	if (encrypted) {
		auto check = Prepare(db, "PRAGMA cipher_integrity_check;");
		Check(sqlite3_step(check.get()) == SQLITE_DONE);
	}
	auto check = Prepare(db, "PRAGMA integrity_check;");
	Check(sqlite3_step(check.get()) == SQLITE_ROW && Text(check.get()) == "ok");
	Check(sqlite3_step(check.get()) == SQLITE_DONE);
}

QByteArray Quote(QByteArray identifier) {
	identifier.replace('"', "\"\"");
	return '"' + identifier + '"';
}

void AddInteger(QCryptographicHash &hash, quint64 value) {
	const auto encoded = qToLittleEndian(value);
	hash.addData(reinterpret_cast<const char*>(&encoded), sizeof(encoded));
}

void AddColumn(QCryptographicHash &hash, sqlite3_stmt *statement, int column) {
	const auto type = sqlite3_column_type(statement, column);
	AddInteger(hash, type);
	if (type == SQLITE_INTEGER) {
		AddInteger(hash, sqlite3_column_int64(statement, column));
	} else if (type == SQLITE_FLOAT) {
		const auto value = sqlite3_column_double(statement, column);
		hash.addData(reinterpret_cast<const char*>(&value), sizeof(value));
	} else if (type == SQLITE_TEXT || type == SQLITE_BLOB) {
		const auto size = sqlite3_column_bytes(statement, column);
		AddInteger(hash, size);
		hash.addData(reinterpret_cast<const char*>(sqlite3_column_blob(statement, column)), size);
	}
}

QByteArray Contents(sqlite3 *db, const QByteArray &schema) {
	auto digest = QCryptographicHash(QCryptographicHash::Sha256);
	auto objects = Prepare(db, "SELECT type,name,tbl_name,sql FROM " + Quote(schema)
		+ ".sqlite_master ORDER BY type,name");
	auto step = SQLITE_OK;
	while ((step = sqlite3_step(objects.get())) == SQLITE_ROW) {
		for (auto column = 0; column != 4; ++column) {
			AddColumn(digest, objects.get(), column);
		}
		if (Text(objects.get()) != "table") {
			continue;
		}
		auto rows = Prepare(db, "SELECT * FROM " + Quote(schema) + '.' + Quote(Text(objects.get(), 1)));
		auto hashes = std::vector<QByteArray>();
		auto rowStep = SQLITE_OK;
		while ((rowStep = sqlite3_step(rows.get())) == SQLITE_ROW) {
			auto row = QCryptographicHash(QCryptographicHash::Sha256);
			AddInteger(row, sqlite3_column_count(rows.get()));
			for (auto column = 0; column != sqlite3_column_count(rows.get()); ++column) {
				AddColumn(row, rows.get(), column);
			}
			hashes.push_back(row.result());
		}
		Check(rowStep == SQLITE_DONE);
		std::sort(hashes.begin(), hashes.end());
		AddInteger(digest, hashes.size());
		for (const auto &hash : hashes) {
			digest.addData(hash);
		}
	}
	Check(step == SQLITE_DONE);
	return digest.result();
}

QByteArray FileHash(const QString &path) {
	auto file = QFile(path);
	Check(file.open(QIODevice::ReadOnly));
	auto hash = QCryptographicHash(QCryptographicHash::Sha256);
	Check(hash.addData(&file));
	return hash.result().toHex();
}

void Flush(const QString &path) {
	auto file = QFile(path);
	Check(file.open(QIODevice::ReadWrite));
	Check(file.flush());
#ifdef Q_OS_WIN
	Check(FlushFileBuffers(reinterpret_cast<HANDLE>(_get_osfhandle(file.handle()))) != 0);
#else
	Check(fsync(file.handle()) == 0);
#endif
}

bool Plaintext(const QString &path) {
	auto file = QFile(path);
	Check(file.open(QIODevice::ReadOnly));
	return file.read(16) == QByteArray("SQLite format 3\0", 16);
}

void Remove(const QString &path) {
	Check(!QFile::exists(path) || QFile::remove(path));
}

void Replace(const QString &source, const QString &destination) {
#ifdef Q_OS_WIN
	Check(MoveFileExW(reinterpret_cast<LPCWSTR>(source.utf16()),
		reinterpret_cast<LPCWSTR>(destination.utf16()),
		MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0);
#else
	Check(std::rename(QFile::encodeName(source).constData(),
		QFile::encodeName(destination).constData()) == 0);
#endif
}

#ifdef Q_OS_WIN
auto LockSource(const QString &path) {
	auto handles = std::vector<std::unique_ptr<void, decltype(&CloseHandle)>>();
	for (const auto &suffix : {"", "-wal", "-journal"}) {
		const auto file = path + suffix;
		if (!QFile::exists(file)) {
			continue;
		}
		const auto handle = CreateFileW(reinterpret_cast<LPCWSTR>(file.utf16()),
			GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		Check(handle != INVALID_HANDLE_VALUE);
		handles.emplace_back(handle, &CloseHandle);
	}
	return handles;
}
#endif

}

DatabaseVault::DatabaseVault(QByteArray key) : _key(std::move(key)) {
	Check(_key.size() == 32);
}

DatabaseVault::~DatabaseVault() {
	OPENSSL_cleanse(_key.data(), _key.size());
}

void DatabaseVault::open(sqlite3 *db) const {
	Check(sqlite3_key(db, _key.constData(), _key.size()) == SQLITE_OK);
	Check(Scalar(db, "PRAGMA cipher_version;").startsWith("4."));
	Execute(db, "PRAGMA cipher_memory_security=ON; PRAGMA temp_store=MEMORY;");
	Check(Scalar(db, "PRAGMA cipher_memory_security;") == "1");
	Scalar(db, "SELECT count(*) FROM sqlite_master;");
	Execute(db, "PRAGMA secure_delete=ON; PRAGMA synchronous=FULL;");
	Check(Scalar(db, "PRAGMA temp_store;") == "2");
}

void DatabaseVault::recover(const QString &path) {
	const auto markerPath = path + ".cipher-commit";
	if (!QFile::exists(markerPath)) {
		return;
	}
	auto marker = QFile(markerPath);
	Check(marker.open(QIODevice::ReadOnly));
	const auto hash = marker.read(65);
	marker.close();
	Check(hash.size() == 64 && QByteArray::fromHex(hash).toHex() == hash);
	const auto valid = [&](const QString &file) {
		if (!QFile::exists(file) || FileHash(file) != hash || Plaintext(file)) {
			return false;
		}
		auto db = Connect(file, true);
		open(db.get());
		Integrity(db.get(), true);
		return true;
	};
	const auto candidate = path + ".cipher-new";
	const auto backup = path + ".cipher-backup";
	if (!valid(path)) {
		if (!valid(candidate)) {
			Check(valid(backup));
			Remove(candidate);
			Check(QFile::copy(backup, candidate));
			Flush(candidate);
		}
		Check(valid(backup));
		for (const auto &suffix : { "-wal", "-shm", "-journal" }) {
			Remove(path + suffix);
		}
		Replace(candidate, path);
		Check(valid(path));
	}
	Remove(path + ".cipher-preparing");
	Remove(markerPath);
}

void DatabaseVault::migrate(const QString &path, bool fullValidation) {
	recover(path);
	if (!QFile::exists(path) || QFileInfo(path).size() == 0) {
		for (const auto &suffix : {"-wal", "-journal", ".cipher-preparing", ".cipher-new", ".cipher-backup"}) {
			Check(!QFile::exists(path + suffix));
		}
		return;
	}
	if (!Plaintext(path)) {
		const auto hasJournal = QFile::exists(path + "-journal")
			|| QFile::exists(path + "-wal")
			|| QFile::exists(path + "-shm");
		try {
			auto db = Connect(path, !hasJournal);
			open(db.get());
			if (fullValidation) {
				Integrity(db.get(), true);
			}
			return;
		} catch (const std::exception &) {
			if (hasJournal) {
				for (const auto &suffix : { "-wal", "-shm", "-journal" }) {
					Remove(path + suffix);
				}
				auto db = Connect(path, true);
				open(db.get());
				if (fullValidation) {
					Integrity(db.get(), true);
				}
				return;
			}
			throw;
		}
	}
	const auto candidate = path + ".cipher-new";
	const auto backup = path + ".cipher-backup";

#ifdef Q_OS_WIN
	auto sourceLocks = LockSource(path);
#endif
	auto source = Connect(path, true);
	Integrity(source.get(), false);
	Execute(source.get(), "BEGIN;");
	const auto before = Contents(source.get(), "main");
	auto tag = QByteArray(32, Qt::Uninitialized);
	auto size = 0U;
	Check(HMAC(EVP_sha256(), _key.constData(), _key.size(),
		reinterpret_cast<const unsigned char*>(before.constData()), before.size(),
		reinterpret_cast<unsigned char*>(tag.data()), &size) != nullptr && size == 32);
	tag = tag.toHex();
	const auto preparingPath = path + ".cipher-preparing";
	if (QFile::exists(preparingPath)) {
		auto preparing = QFile(preparingPath);
		Check(preparing.open(QIODevice::ReadOnly));
		Check(preparing.read(65) == tag);
		preparing.close();
		for (const auto &stage : {candidate, backup}) {
			Check(!QFile::exists(stage) || !Plaintext(stage));
			for (const auto &suffix : {"", "-wal", "-shm", "-journal"}) {
				Remove(stage + suffix);
			}
		}
	} else {
		Check(!QFile::exists(candidate) && !QFile::exists(backup));
		auto preparing = QSaveFile(preparingPath);
		Check(preparing.open(QIODevice::WriteOnly));
		Check(preparing.write(tag) == tag.size());
		Check(preparing.commit());
		Flush(preparingPath);
	}
	const auto userVersion = Scalar(source.get(), "PRAGMA user_version;");
	const auto applicationId = Scalar(source.get(), "PRAGMA application_id;");
	Execute(source.get(), "COMMIT;");
	source.reset();
	auto target = Connect(candidate, false);
	open(target.get());
	{
		auto attach = Prepare(target.get(), "ATTACH DATABASE ? AS legacy KEY '';");
		const auto uri = QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toEncoded() + "?mode=ro";
		Check(sqlite3_bind_text(attach.get(), 1, uri.constData(), -1, SQLITE_TRANSIENT) == SQLITE_OK);
		Check(sqlite3_step(attach.get()) == SQLITE_DONE);
	}
	Execute(target.get(), "BEGIN;");
	Check(Contents(target.get(), "legacy") == before);
	Execute(target.get(), "SELECT sqlcipher_export('main','legacy');");
	Execute(target.get(), ("PRAGMA main.user_version=" + userVersion).constData());
	Execute(target.get(), ("PRAGMA main.application_id=" + applicationId).constData());
	Check(Contents(target.get(), "main") == before);
	Execute(target.get(), "COMMIT;");
	Execute(target.get(), "DETACH DATABASE legacy;");
	target.reset();
	{
		auto db = Connect(candidate, true);
		open(db.get());
		Integrity(db.get(), true);
		Check(Contents(db.get(), "main") == before);
	}
	Flush(candidate);
	Check(QFile::copy(candidate, backup));
	Flush(backup);
	{
		auto db = Connect(backup, true);
		open(db.get());
		Integrity(db.get(), true);
		Check(Contents(db.get(), "main") == before);
	}
	const auto hash = FileHash(candidate);
	Check(FileHash(backup) == hash);
	auto marker = QSaveFile(path + ".cipher-commit");
	Check(marker.open(QIODevice::WriteOnly));
	Check(marker.write(hash) == hash.size());
	Check(marker.commit());
	Flush(marker.fileName());
#ifdef Q_OS_WIN
	sourceLocks.clear();
#endif
	recover(path);
}

void DatabaseVault::prepare(const QString &directory, bool fullValidation) {
	auto dir = QDir(directory);
	Check(dir.mkpath("."));
	auto lock = QLockFile(dir.filePath("ayudata-encryption.lock"));
	Check(lock.tryLock(0));
	for (const auto &name : dir.entryList({ "ayudata*.db.cipher-commit" }, QDir::Files)) {
		recover(dir.filePath(name.left(name.size() - int(sizeof(".cipher-commit") - 1))));
	}
	for (const auto &suffix : {"-wal", "-journal", ".cipher-preparing"}) {
		const auto tail = QString::fromLatin1(suffix);
		for (const auto &name : dir.entryList({ "ayudata*.db" + tail }, QDir::Files)) {
			Check(QFile::exists(dir.filePath(name.left(name.size() - tail.size()))));
		}
	}
	for (const auto &name : dir.entryList({ "ayudata_*.db" }, QDir::Files)) {
		const auto path = dir.filePath(name);
		if (!Plaintext(path)
			&& (name.startsWith("ayudata_reset_")
				|| (QFile::exists(path + ".cipher-backup")
					&& (!fullValidation || FileHash(path) == FileHash(path + ".cipher-backup"))))) {
			continue;
		}
		migrate(path, fullValidation);
	}
	migrate(dir.filePath("ayudata.db"), fullValidation);
}

}
