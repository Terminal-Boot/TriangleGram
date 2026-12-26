#include <QtGui/QGuiApplication>

#include "codegen/emoji/options.h"
#include "codegen/emoji/generator.h"

int main(int argc, char *argv[]) {
	const auto generateImages = [&] {
		for (auto i = 0; i != argc; ++i) {
			if (argv[i] == std::string("--images")) {
				return true;
			}
		}
		return false;
	}();
	const auto app = generateImages
		? std::make_unique<QGuiApplication>(argc, argv)
		: std::make_unique<QCoreApplication>(argc, argv);
	const auto options = codegen::emoji::parseOptions();
	codegen::emoji::Generator generator(options);
	return generator.generate();
}
