#pragma once

#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtCore/QTextStream>

namespace codegen {
namespace common {

struct ProjectInfo {
	QString name;
	QString source;
	bool forceReGenerate;
};

class CppFile {
public:
	CppFile(const QString &path, const ProjectInfo &project);

	QTextStream &stream() {
		return stream_;
	}

	CppFile &newline() {
		stream() << "\n";
		return *this;
	}
	CppFile &include(const QString &header);
	CppFile &includeFromLibrary(const QString &header);

	CppFile &pushNamespace(const QString &name = QString());
	CppFile &popNamespace();

	bool finalize();

private:
	QString filepath_;
	QByteArray content_;
	QTextStream stream_;
	QVector<QString> namespaces_;
	bool forceReGenerate_;

};

bool TouchTimestamp(const QString &basepath);

}
}
