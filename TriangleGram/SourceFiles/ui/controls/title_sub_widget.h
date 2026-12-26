#pragma once

namespace style {
struct TextStyle;
}

namespace Ui {

class RpWidget;

not_null<RpWidget*> CreateTitleSubWidget(
	not_null<RpWidget*> parent,
	const style::TextStyle &st,
	rpl::producer<QString> text,
	rpl::producer<style::align> align,
	rpl::producer<int> top);

}
