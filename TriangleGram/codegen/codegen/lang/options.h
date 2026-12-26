#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>

namespace codegen {
namespace lang {

struct Options {
	QString outputPath = ".";
	QString inputPath;

	QString sourcesPath;

	bool subsetsOnly = false;
};

Options parseOptions();

}
}
