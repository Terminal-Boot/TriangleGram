#include "core/github_release.h"

#include <iostream>

int main() {
	const auto check = [](std::string_view body) {
		return Core::Updates::ReleasePackage(body, 7004004, "win-x64");
	};
	if (check("7004005\r\n") != "https://github.com/Terminal-Boot/"
			"TriangleGram/releases/latest/download/td-update-win-x64-7004005"
		|| check("7004004") != ""
		|| check("7004003\n") != "") {
		std::cerr << "Unexpected update selection\n";
		return 1;
	}
	for (const auto invalid : { "", "0", "0123456", "-1", "7004005/",
			"7004005:https://example.org", "1000000000", "7004005\n\n" }) {
		if (check(invalid)) {
			std::cerr << "Accepted invalid metadata: " << invalid << '\n';
			return 1;
		}
	}
}
