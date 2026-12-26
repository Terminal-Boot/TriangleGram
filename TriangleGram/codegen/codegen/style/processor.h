#pragma once

#include <memory>
#include <QtCore/QString>
#include "codegen/style/options.h"

namespace codegen {
namespace style {
namespace structure {
class Module;
}
class ParsedFile;

class Processor {
public:
	explicit Processor(const Options &options);
	Processor(const Processor &other) = delete;
	Processor &operator=(const Processor &other) = delete;

	int launch();

	~Processor();

private:
	bool write(const structure::Module &module) const;

	const Options &options_;

};

}
}
