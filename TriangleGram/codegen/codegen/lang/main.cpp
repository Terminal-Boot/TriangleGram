#include <QtCore/QCoreApplication>

#include "codegen/lang/options.h"
#include "codegen/lang/processor.h"

int main(int argc, char *argv[]) {
	QCoreApplication app(argc, argv);

	auto options = codegen::lang::parseOptions();
	if (options.inputPath.isEmpty()) {
		return -1;
	}

	codegen::lang::Processor processor(options);
	return processor.launch();
}
