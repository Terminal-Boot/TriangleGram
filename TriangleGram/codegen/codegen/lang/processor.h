#pragma once

#include <memory>
#include <QtCore/QString>
#include "codegen/lang/options.h"

namespace codegen {
namespace lang {
class ParsedFile;
struct LangPack;

class Processor {
public:
	explicit Processor(const Options &options);
	Processor(const Processor &other) = delete;
	Processor &operator=(const Processor &other) = delete;

	int launch();

	~Processor();

private:
	bool write(const LangPack &langpack) const;

	std::unique_ptr<ParsedFile> parser_;
	const Options &options_;

};

}
}
