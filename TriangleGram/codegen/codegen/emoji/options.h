#pragma once

#include <vector>
#include <QtCore/QString>

namespace codegen {
namespace emoji {

struct Options {
	QString outputPath = ".";
	QString dataPath;
	QString replacesPath;
	std::vector<QString> oldDataPaths;
	QString writeImages;
};

Options parseOptions();

}
}
