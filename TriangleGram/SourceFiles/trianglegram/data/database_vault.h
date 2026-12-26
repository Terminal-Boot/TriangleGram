#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QString>

struct sqlite3;

namespace TriangleGramDatabase {

class DatabaseVault final {
public:
	explicit DatabaseVault(QByteArray key);
	~DatabaseVault();
	DatabaseVault(const DatabaseVault &) = delete;
	DatabaseVault &operator=(const DatabaseVault &) = delete;
	void prepare(const QString &directory, bool fullValidation = false);
	void open(sqlite3 *database) const;

private:
	void migrate(const QString &path, bool fullValidation);
	void recover(const QString &path);
	QByteArray _key;
};

}
