#pragma once

#include "base/variant.h"
#include "ui/emoji_config.h"

namespace Ui::Text {

inline constexpr auto kIsolatedEmojiLimit = 3;

struct IsolatedEmoji {
	using Item = std::variant<v::null_t, EmojiPtr, QString>;
	using Items = std::array<Item, kIsolatedEmojiLimit>;
	Items items = {};

	[[nodiscard]] bool empty() const {
		return v::is_null(items[0]);
	}
	[[nodiscard]] explicit operator bool() const {
		return !empty();
	}
	[[nodiscard]] bool operator<(const IsolatedEmoji &other) const {
		return items < other.items;
	}
	[[nodiscard]] bool operator==(const IsolatedEmoji &other) const {
		return items == other.items;
	}
	[[nodiscard]] bool operator>(const IsolatedEmoji &other) const {
		return other < *this;
	}
	[[nodiscard]] bool operator<=(const IsolatedEmoji &other) const {
		return !(other < *this);
	}
	[[nodiscard]] bool operator>=(const IsolatedEmoji &other) const {
		return !(*this < other);
	}
	[[nodiscard]] bool operator!=(const IsolatedEmoji &other) const {
		return !(*this == other);
	}
};

struct OnlyCustomEmoji {
	struct Item {
		QString entityData;
		int spacesBefore = 0;
	};
	std::vector<std::vector<Item>> lines;

	[[nodiscard]] bool empty() const {
		return lines.empty();
	}
	[[nodiscard]] explicit operator bool() const {
		return !empty();
	}
};

}
