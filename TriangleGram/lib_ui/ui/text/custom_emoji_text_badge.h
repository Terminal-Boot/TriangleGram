#pragma once

#include "ui/style/style_core_types.h"
#include "ui/text/custom_emoji_helper.h"

namespace style {
struct RoundButton;
}

namespace st {
extern const style::RoundButton &customEmojiTextBadge;
extern const style::margins &customEmojiTextBadgeMargin;
}

namespace Ui::Text {

[[nodiscard]] PaletteDependentEmoji CustomEmojiTextBadge(
	const QString &text,
	const style::RoundButton &st = st::customEmojiTextBadge,
	const style::margins &margin = st::customEmojiTextBadgeMargin);

}
