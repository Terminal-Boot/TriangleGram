#include "boxes/peer_list_section_headers.h"

#include "trianglegram/trianglegram_ui_settings.h"
#include "ui/painter.h"
#include "styles/style_boxes.h"
#include "styles/palette.h"

void PeerListSectionHeaders::rebuild(
		int count,
		int rowHeight,
		Fn<QString(int index)> section) {
	_count = count;
	_rowHeight = rowHeight;
	_total = 0;
	_prefix.resize(count);
	auto previous = QString();
	for (auto i = 0; i != count; ++i) {
		const auto letter = section(i);
		const auto header = !letter.isEmpty()
			&& (i == 0 || letter != previous);
		if (header) {
			++_total;
		}
		_prefix[i] = _total;
		previous = letter;
	}
}

void PeerListSectionHeaders::clear() {
	_prefix.clear();
	_total = 0;
	_count = 0;
}

bool PeerListSectionHeaders::hasHeader(int index) const {
	if (index < 0 || index >= int(_prefix.size())) {
		return false;
	}
	return (index == 0)
		? (_prefix[0] > 0)
		: (_prefix[index] > _prefix[index - 1]);
}

int PeerListSectionHeaders::contentTop(int index) const {
	const auto headers = (index >= 0 && index < int(_prefix.size()))
		? _prefix[index]
		: 0;
	return index * _rowHeight + headers * st::contactsSortHeaderHeight;
}

int PeerListSectionHeaders::fullHeight() const {
	return _count * _rowHeight + _total * st::contactsSortHeaderHeight;
}

int PeerListSectionHeaders::firstRowEndingAfter(int y) const {
	auto low = 0, high = _count;
	while (low < high) {
		const auto middle = (low + high) / 2;
		if (contentTop(middle) + _rowHeight <= y) {
			low = middle + 1;
		} else {
			high = middle;
		}
	}
	return low;
}

int PeerListSectionHeaders::rowFromY(int y) const {
	const auto index = firstRowEndingAfter(y);
	return (index < _count && y >= contentTop(index)) ? index : -1;
}

void PeerListSectionHeaders::paint(
		Painter &p,
		int outerWidth,
		const QString &text) const {
	p.setFont(st::contactsSortHeaderFont);
	if (TriangleGramUiSettings::isModernUi() && !text.isEmpty()) {
		const auto height = st::contactsSortHeaderHeight - style::ConvertScale(6);
		const auto skip = style::ConvertScale(16);
		const auto width = std::max(height,
			st::contactsSortHeaderFont->width(text) + style::ConvertScale(14));
		const auto badge = style::rtlrect(
			skip, (st::contactsSortHeaderHeight - height) / 2,
			width, height, outerWidth);
		p.save();
		auto hq = PainterHighQualityEnabler(p);
		auto tint = st::windowBgActive->c;
		tint.setAlpha(32);
		p.setPen(Qt::NoPen);
		p.setBrush(tint);
		p.drawRoundedRect(badge, height / 2., height / 2.);
		p.setPen(st::windowActiveTextFg);
		p.drawText(badge, Qt::AlignCenter, text);
		p.restore();
		return;
	}
	p.setPen(st::contactsSortHeaderFg);
	p.drawTextLeft(
		st::contactsSortHeaderPosition.x(),
		st::contactsSortHeaderPosition.y(),
		outerWidth,
		text);
}
