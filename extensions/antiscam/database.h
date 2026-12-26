#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace AntiScam {

inline constexpr size_t MaxDatabaseBytes = 4 * 1024 * 1024;
using Database = std::unordered_map<uint64_t, std::string>;
std::optional<Database> ParseDatabase(std::string_view contents);

}
