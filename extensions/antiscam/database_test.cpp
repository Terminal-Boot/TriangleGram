#include "database.h"

#include <cstdio>
#include <stdexcept>

namespace {

void Check(bool condition) {
	if (!condition) throw std::runtime_error("AntiScam database regression");
}

}

int main() {
	const auto database = AntiScam::ParseDatabase(
		R"({"123":"https://t.me/evidence/1","456":"","latest_msg_id":1128})");
	Check(database && database->size() == 2);
	Check(database->at(123) == "https://t.me/evidence/1");
	Check(database->at(456).empty());
	Check(database->find(789) == database->end());
	Check(AntiScam::ParseDatabase("{}").has_value());
	for (const auto invalid : { "", "[]", "null", "{", "{\"0\":\"\"}",
		"{\"-1\":\"\"}", "{\"01\":\"\"}", "{\"123\":5}",
		"{\"9223372036854775808\":\"\"}", "{\"123x\":\"\"}",
		"{\"123\":{\"nested\":[[[[]]]]}}" }) {
		Check(!AntiScam::ParseDatabase(invalid));
	}
	Check(!AntiScam::ParseDatabase(std::string(AntiScam::MaxDatabaseBytes + 1, ' ')));
	Check(!AntiScam::ParseDatabase("{\"123\":\"" + std::string(2048, 'a') + "\"}"));
	std::puts("PASS AntiScam database IDs, empty evidence, malformed input and limits");
}
