#include "database.h"

#include "json.hpp"
#include <charconv>
#include <limits>
#include <stdexcept>

namespace AntiScam {

std::optional<Database> ParseDatabase(std::string_view contents) {
	if (contents.empty() || contents.size() > MaxDatabaseBytes) return std::nullopt;
	try {
		const auto json = nlohmann::json::parse(contents.begin(), contents.end(),
			[](int depth, nlohmann::json::parse_event_t, nlohmann::json&) {
				if (depth > 2) throw std::invalid_argument("Database nesting limit");
				return true;
			});
		if (!json.is_object() || json.size() > 100000) return std::nullopt;
		auto result = Database();
		result.reserve(json.size());
		for (auto i = json.begin(); i != json.end(); ++i) {
			const auto &key = i.key();
			if (key == "latest_msg_id") continue;
			uint64_t id = 0;
			const auto [end, error] = std::from_chars(key.data(), key.data() + key.size(), id);
			if (error != std::errc() || end != key.data() + key.size() || !id
				|| id > uint64_t(std::numeric_limits<int64_t>::max())
				|| key.front() == '0' || !i.value().is_string()) return std::nullopt;
			auto evidence = i.value().get<std::string>();
			if (evidence.size() >= 2048) return std::nullopt;
			result.emplace(id, std::move(evidence));
		}
		return result;
	} catch (const std::exception&) {
		return std::nullopt;
	}
}

}
