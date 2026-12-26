#include "ui/screen_reader_mode.h"

#include "base/screen_reader_state.h"

namespace Ui {
namespace {

rpl::variable<bool> &DisabledVariable() {
	static auto result = rpl::variable<bool>(false);
	return result;
}

}

void SetScreenReaderModeDisabled(bool disabled) {
	DisabledVariable() = disabled;
}

bool ScreenReaderModeDisabled() {
	return DisabledVariable().current();
}

bool ScreenReaderModeActive() {
	return !DisabledVariable().current()
		&& base::ScreenReaderState::Instance()->active();
}

rpl::producer<bool> ScreenReaderModeActiveValue() {
	return rpl::combine(
		DisabledVariable().value(),
		base::ScreenReaderState::Instance()->activeValue()
	) | rpl::map([](bool disabled, bool detected) {
		return !disabled && detected;
	}) | rpl::distinct_until_changed();
}

}
