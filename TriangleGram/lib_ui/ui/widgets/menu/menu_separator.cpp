#include "ui/widgets/menu/menu_separator.h"

#include "trianglegram/trianglegram_ui_settings.h"
#include "ui/painter.h"
#include "styles/style_widgets.h"

namespace Ui::Menu {

Separator::Separator(
	not_null<Menu*> parent,
	const style::Menu &st,
	const style::MenuSeparator &separator,
	not_null<QAction*> action)
: ItemBase(parent, st)
, _lineWidth(separator.width)
, _padding(separator.padding)
, _fg(separator.fg)
, _bg(st.itemBg)
, _height(_padding.top() + _lineWidth + _padding.bottom())
, _action(action) {
	setEnabled(false);
	fitToMenuWidth();
	paintRequest(
	) | rpl::on_next([=] {
		Painter p(this);

		p.fillRect(0, 0, width(), _height, _bg);
		const auto modern = TriangleGramUiSettings::isModernUi();
		const auto inset = modern ? style::ConvertScale(16) : 0;
		const auto left = std::max(_padding.left(), inset);
		const auto right = std::max(_padding.right(), inset);
		const auto line = modern ? std::min(_lineWidth, st::lineWidth) : _lineWidth;
		if (width() > left + right && line > 0) {
			p.fillRect(
				left,
				_padding.top() + (_lineWidth - line) / 2,
				width() - left - right,
				line,
				_fg);
		}
	}, lifetime());
}

not_null<QAction*> Separator::action() const {
	return _action;
}

bool Separator::isEnabled() const {
	return false;
}

int Separator::contentHeight() const {
	return _height;
}

}
