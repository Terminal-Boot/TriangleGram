#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>

namespace codegen {
namespace style {

struct Options {
	QStringList includePaths = { "." };
	QString outputPath = ".";
	QString timestampPath;
	QStringList inputPaths;
	bool isPalette = false;

	QString renderSvgInput;
	QString renderSvgOutput;
	int renderSvgSize = 512;
};

Options parseOptions();

}
}
