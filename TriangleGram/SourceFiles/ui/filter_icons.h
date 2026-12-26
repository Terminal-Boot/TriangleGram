#pragma once

namespace style {
namespace internal {
class Icon;
}
}

namespace Data {
class ChatFilter;
}

namespace Ui {

enum class FilterIcon : uchar {
	Cat,
	Book,
	Money,
	Game,
	Light,
	Like,
	Note,
	Palette,
	Travel,
	Sport,
	Favorite,
	Study,
	Airplane,
	Private,
	Groups,
	All,
	Unread,
	Bots,
	Crown,
	Flower,
	Home,
	Love,
	Mask,
	Party,
	Trade,
	Work,
	Unmuted,
	Channels,
	Custom,
	Setup,

	Edit,
};

struct FilterIcons {
	not_null<const style::internal::Icon*> normal;
	not_null<const style::internal::Icon*> active;
	not_null<const style::internal::Icon*> tabs;
	not_null<const style::internal::Icon*> userpic;
	QString emoji;
};

[[nodiscard]] const FilterIcons &LookupFilterIcon(FilterIcon icon);
[[nodiscard]] std::optional<FilterIcon> LookupFilterIconByEmoji(
	const QString &emoji);

[[nodiscard]] FilterIcon ComputeDefaultFilterIcon(
	const Data::ChatFilter &filter);
[[nodiscard]] FilterIcon ComputeFilterIcon(const Data::ChatFilter &filter);

}
