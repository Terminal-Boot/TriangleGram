#pragma once

#include <charconv>
#include <optional>
#include <string>
#include <string_view>

namespace Core::Updates {

inline constexpr auto ReleaseAssets =
	"https://github.com/Terminal-Boot/TriangleGram/releases/latest/download/";

[[nodiscard]] inline std::optional<std::string> ReleasePackage(
		std::string_view metadata,
		int installed,
		std::string_view platform) {
	if (metadata.ends_with("\n")) {
		metadata.remove_suffix(1);
		if (metadata.ends_with("\r")) {
			metadata.remove_suffix(1);
		}
	}
	if (metadata.empty() || metadata.size() > 9 || metadata.front() == '0') {
		return std::nullopt;
	}
	auto version = 0;
	const auto end = metadata.data() + metadata.size();
	const auto parsed = std::from_chars(metadata.data(), end, version);
	if (parsed.ec != std::errc() || parsed.ptr != end || version <= 1016) {
		return std::nullopt;
	}
	if (version <= installed) {
		return std::string();
	}
	return std::string(ReleaseAssets) + "td-update-"
		+ std::string(platform) + "-" + std::to_string(version);
}

} // namespace Core::Updates
