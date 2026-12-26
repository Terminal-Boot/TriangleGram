#pragma once

namespace style {
struct Box;
struct FlatLabel;
struct IconButton;
struct InputField;
}

namespace Ui {
class Show;
}

namespace Window {

struct UnlockPasscodeBoxStyle {
	not_null<const style::Box*> box;
	not_null<const style::IconButton*> close;
	not_null<const style::FlatLabel*> description;
	not_null<const style::InputField*> field;
	not_null<const style::FlatLabel*> error;
};

[[nodiscard]] bool ShowUnlockPasscodeBox(
	std::shared_ptr<Ui::Show> show,
	UnlockPasscodeBoxStyle st,
	Fn<void()> unlocked);

}
