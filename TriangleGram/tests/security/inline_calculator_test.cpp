#include "trianglegram/features/inline_calculator.h"
#include <cstdlib>
#include <iostream>
#include <string>

void Check(bool condition) {
	if (!condition) std::abort();
}

int main() {
	const auto value = [](std::string_view input, double expected) {
		const auto result = TriangleGram::InlineCalculator(input).evaluate();
		Check(result && std::abs(*result - expected) < 1e-9);
	};
	value("125*8", 1000);
	value("2+3*4", 14);
	value("(2+3)*4", 20);
	value("2^3^2", 512);
	value("-2^2", -4);
	value("(-2)^2", 4);
	value("2*-3", -6);
	value(" 1.5 + 2.25 ", 3.75);
	value("10%3", 1);
	value("1e3/2", 500);
	value("2^-2", .25);
	for (const auto input : { "", "123", "123=", "hello 2+2", "1/0", "1%0", "2+", "(2+3", "2+3)", "2**3", "nan+1", "inf+1", "1e309+1", "10^9999", "(-1)^0.5", "https://x/1+2" }) {
		Check(!TriangleGram::InlineCalculator(input).evaluate());
	}
	Check(!TriangleGram::InlineCalculator(std::string(40, '(') + "1+2" + std::string(40, ')')).evaluate());
	Check(!TriangleGram::InlineCalculator(std::string(300, '1') + "+1").evaluate());
	std::cout << "PASS inline arithmetic, precedence, finite results and input/depth budgets\n";
}
