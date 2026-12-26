#pragma once

#include <charconv>
#include <cmath>
#include <optional>
#include <string_view>

namespace TriangleGram {

class InlineCalculator final {
public:
	explicit InlineCalculator(std::string_view input) : _input(input) {
	}

	std::optional<double> evaluate() {
		if (_input.size() > 256) return std::nullopt;
		auto result = expression(0, 0);
		spaces();
		return result && _position == _input.size() && _operations
			? result : std::nullopt;
	}

private:
	void spaces() {
		while (_position < _input.size() && _input[_position] == ' ') ++_position;
	}

	std::optional<double> expression(int minimum, int depth) {
		if (depth > 32) return std::nullopt;
		spaces();
		if (_position == _input.size()) return std::nullopt;
		auto left = std::optional<double>();
		const auto first = _input[_position];
		if (first == '+' || first == '-') {
			++_position;
			left = expression(3, depth + 1);
			if (left && first == '-') *left = -*left;
		} else if (first == '(') {
			++_position;
			left = expression(0, depth + 1);
			spaces();
			if (_position == _input.size() || _input[_position++] != ')') return std::nullopt;
		} else {
			auto value = 0.;
			const auto start = _input.data() + _position;
			const auto parsed = std::from_chars(start, _input.data() + _input.size(), value);
			if (parsed.ec != std::errc() || !std::isfinite(value)) return std::nullopt;
			_position += parsed.ptr - start;
			left = value;
		}
		while (left) {
			spaces();
			if (_position == _input.size()) break;
			const auto op = _input[_position];
			const auto precedence = (op == '+' || op == '-') ? 1
				: (op == '*' || op == '/' || op == '%') ? 2
				: (op == '^') ? 4 : -1;
			if (precedence < minimum) break;
			++_position;
			++_operations;
			const auto right = expression(precedence + (op != '^'), depth + 1);
			if (!right || ((op == '/' || op == '%') && *right == 0.)) return std::nullopt;
			switch (op) {
			case '+': *left += *right; break;
			case '-': *left -= *right; break;
			case '*': *left *= *right; break;
			case '/': *left /= *right; break;
			case '%': *left = std::fmod(*left, *right); break;
			case '^': *left = std::pow(*left, *right); break;
			}
			if (!std::isfinite(*left)) return std::nullopt;
		}
		return left;
	}

	std::string_view _input;
	std::size_t _position = 0;
	int _operations = 0;
};

}
