#pragma once

namespace HistoryView {

enum class DoubleClickQuickAction {
	Reply,
	React,
	None,
};

[[nodiscard]] DoubleClickQuickAction CurrentQuickAction();

}
