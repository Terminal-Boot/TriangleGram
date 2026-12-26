#include "trianglegram/ui/components/icon_picker.h"

#include "tray.h"
#include "trianglegram/trianglegram_settings.h"
#include "trianglegram/ui/trianglegram_logo.h"
#include "core/application.h"
#include "main/main_domain.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"
#include "styles/style_trianglegram_styles.h"
#include "ui/painter.h"
#include "window/main_window.h"

#ifdef Q_OS_WIN
#include "trianglegram/utils/windows_utils.h"
#endif

namespace {

struct IconEntry {
	QString id;
	QString title;
};

const std::vector<IconEntry> &Entries() {
	static const auto result = std::vector<IconEntry>{
		{ TriangleGramAssets::DEFAULT_ICON, QString::fromUtf8("Фиолетовый") },
		{ TriangleGramAssets::ALT_ICON, QString::fromUtf8("Океан") },
		{ TriangleGramAssets::DISCORD_ICON, QString::fromUtf8("Blurple") },
		{ TriangleGramAssets::SPOTIFY_ICON, QString::fromUtf8("Изумруд") },
		{ TriangleGramAssets::EXTERA_ICON, QString::fromUtf8("Малиновый") },
		{ TriangleGramAssets::NOTHING_ICON, QString::fromUtf8("Монохром") },
		{ TriangleGramAssets::BARD_ICON, QString::fromUtf8("Аврора") },
		{ TriangleGramAssets::YAPLUS_ICON, QString::fromUtf8("Янтарь") },
		{ TriangleGramAssets::WIN95_ICON, QString::fromUtf8("Тиффани") },
		{ TriangleGramAssets::CHIBI_ICON, QString::fromUtf8("Светлый") },
		{ TriangleGramAssets::CHIBI2_ICON, QString::fromUtf8("Неон") },
		{ TriangleGramAssets::EXTERA2_ICON, QString::fromUtf8("Аметист") },
	};
	return result;
}

[[nodiscard]] int RowsCount() {
	const auto count = int(Entries().size());
	return (count + IconPicker::kColumns - 1) / IconPicker::kColumns;
}

[[nodiscard]] int RowHeight() {
	return st::iconPickerIconSize + style::ConvertScale(34);
}

void ApplyIcon() {
#ifdef Q_OS_WIN
	TriangleGramAssets::loadAppIco();
	reloadAppIconFromTaskBar();
#endif

	Window::OverrideApplicationIcon(TriangleGramAssets::currentAppLogo());
	Core::App().refreshApplicationIcon();
	Core::App().tray().updateIconCounters();
	Core::App().domain().notifyUnreadBadgeChanged();
}

}

IconPicker::IconPicker(QWidget *parent)
: RpWidget(parent) {
	setMouseTracking(true);
	widthValue() | rpl::on_next([=](int w) {
		const auto gap = style::ConvertScale(8);
		const auto totalRows = RowsCount();
		resize(w, totalRows * RowHeight() + (totalRows - 1) * gap);
	}, lifetime());
}

QRect IconPicker::cellRect(int row, int col) const {
	const auto gap = style::ConvertScale(8);
	const auto cellW = (width() - gap * (kColumns - 1)) / kColumns;
	const auto cellH = RowHeight();
	return QRect(col * (cellW + gap), row * (cellH + gap), cellW, cellH);
}

int IconPicker::indexAt(QPoint pos) const {
	const auto &entries = Entries();
	const auto totalRows = RowsCount();
	for (auto row = 0; row != totalRows; ++row) {
		for (auto col = 0; col != kColumns; ++col) {
			const auto idx = row * kColumns + col;
			if (idx >= int(entries.size())) {
				break;
			}
			if (cellRect(row, col).contains(pos)) {
				return idx;
			}
		}
	}
	return -1;
}

void IconPicker::paintEvent(QPaintEvent *e) {
	Painter p(this);
	PainterHighQualityEnabler hq(p);

	const auto &entries = Entries();
	const auto totalRows = RowsCount();
	const auto iconSize = st::iconPickerIconSize;
	const auto radius = style::ConvertScale(12);
	const auto current = TriangleGramSettings::getInstance().appIcon();

	for (auto row = 0; row != totalRows; ++row) {
		for (auto col = 0; col != kColumns; ++col) {
			const auto idx = row * kColumns + col;
			if (idx >= int(entries.size())) {
				break;
			}
			const auto &entry = entries[idx];
			const auto rect = cellRect(row, col);
			auto icon = QImage();
			if (const auto it = _cachedIcons.find(entry.id); it != _cachedIcons.end()) {
				icon = it->second;
			} else {
				icon = _cachedIcons[entry.id] = TriangleGramAssets::loadPreview(entry.id);
			}

			auto activeProgress = 0.0;
			if (entry.id == current) {
				activeProgress = _wasSelected.isEmpty() ? 1.0 : _animation.value(1.0);
			} else if (entry.id == _wasSelected) {
				activeProgress = 1.0 - _animation.value(1.0);
			}
			const auto hovered = (_hovered == idx);

			p.save();
			p.setPen(Qt::NoPen);
			if (activeProgress > 0.01) {
				auto bg = st::windowBgActive->c;
				bg.setAlphaF(0.14 * activeProgress);
				p.setBrush(bg);
				p.drawRoundedRect(rect, radius, radius);
			} else if (hovered) {
				p.setBrush(st::windowBgOver);
				p.drawRoundedRect(rect, radius, radius);
			}

			if (activeProgress > 0.01) {
				auto border = st::windowBgActive->c;
				border.setAlphaF(0.85 * activeProgress);
				p.setPen(QPen(border, style::ConvertScale(2)));
				p.setBrush(Qt::NoBrush);
				p.drawRoundedRect(
					QRectF(rect).marginsRemoved(QMarginsF(1., 1., 1., 1.)),
					radius - 1.,
					radius - 1.);
			}
			p.restore();

			const auto iconX = rect.x() + (rect.width() - iconSize) / 2;
			const auto iconY = rect.y() + style::ConvertScale(6);
			p.drawImage(QRect(iconX, iconY, iconSize, iconSize), icon);

			p.setFont(st::normalFont);
			p.setPen((entry.id == current) ? st::windowActiveTextFg : st::windowSubTextFg);
			const auto textRect = QRect(
				rect.x() + style::ConvertScale(4),
				iconY + iconSize + style::ConvertScale(2),
				rect.width() - style::ConvertScale(8),
				st::normalFont->height);
			p.drawText(
				textRect,
				Qt::AlignCenter,
				st::normalFont->elided(entry.title, textRect.width()));
		}
	}
}

void IconPicker::mouseMoveEvent(QMouseEvent *e) {
	const auto idx = indexAt(e->pos());
	if (_hovered != idx) {
		_hovered = idx;
		setCursor((_hovered >= 0) ? style::cur_pointer : style::cur_default);
		update();
	}
}

void IconPicker::leaveEventHook(QEvent *e) {
	if (_hovered != -1) {
		_hovered = -1;
		setCursor(style::cur_default);
		update();
	}
}

void IconPicker::mousePressEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton) {
		return;
	}
	const auto idx = indexAt(e->pos());
	const auto &entries = Entries();
	if (idx < 0 || idx >= int(entries.size())) {
		return;
	}
	const auto &iconName = entries[idx].id;
	auto &settings = TriangleGramSettings::getInstance();
	if (settings.appIcon() == iconName) {
		return;
	}
	_wasSelected = settings.appIcon();
	_animation.start([=] { update(); }, 0.0, 1.0, 200, anim::easeOutCubic);
	settings.setAppIcon(iconName);
	ApplyIcon();
	update();
}
