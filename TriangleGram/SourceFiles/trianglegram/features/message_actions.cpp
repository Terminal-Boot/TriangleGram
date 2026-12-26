#include "trianglegram/features/message_actions.h"

#include "lang/lang_keys.h"
#include "base/event_filter.h"
#include "styles/style_menu_icons.h"
#include "ui/painter.h"
#include "ui/widgets/menu/menu_item_base.h"
#include "ui/widgets/menu/menu_item_surface.h"
#include "ui/widgets/popup_menu.h"
#include <QtCore/QPointer>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>

namespace TriangleGram {
namespace {

struct QuickAction {
	QPointer<QAction> action;
	const style::icon *icon = nullptr;
};

class QuickActionRow final : public Ui::Menu::ItemBase {
public:
	QuickActionRow(not_null<Ui::PopupMenu*> menu, std::vector<QuickAction> entries)
	: ItemBase(menu->menu(), menu->st().menu)
	, _action(Ui::CreateChild<QAction>(this))
	, _style(menu->st().menu)
	, _entries(std::move(entries)) {
		setMinWidth(int(_entries.size()) * style::ConvertScale(48));
		fitToMenuWidth();
		enableMouseSelecting();
		setAccessibleName(QString::fromUtf8("Быстрые действия"));
		const auto mouseFilter = [this](not_null<QEvent*> event) {
			const auto type = event->type();
			if (type != QEvent::MouseMove && type != QEvent::MouseButtonPress
				&& type != QEvent::MouseButtonRelease) return base::EventFilterResult::Continue;
			const auto mouse = static_cast<QMouseEvent*>(event.get());
			const auto index = isVisible() ? indexAt(mapFromGlobal(mouse->globalPos())) : -1;
			if (index >= 0) {
				_hovered = index;
				update();
			}
			if (type == QEvent::MouseButtonPress && index >= 0 && mouse->button() == Qt::LeftButton) {
				_pressed = index;
				return base::EventFilterResult::Cancel;
			}
			if (type == QEvent::MouseButtonRelease && _pressed >= 0) {
				const auto trigger = index == std::exchange(_pressed, -1) && mouse->button() == Qt::LeftButton;
				if (trigger) setClicked();
				return base::EventFilterResult::Cancel;
			}
			return base::EventFilterResult::Continue;
		};
		base::install_event_filter(this, menu.get(), mouseFilter);
		base::install_event_filter(this, menu->menu(), mouseFilter);
		setActionTriggered([this, popup = QPointer<Ui::PopupMenu>(menu.get())] {
			const auto popupGuard = popup;
			const auto index = std::max(_hovered, 0);
			const auto selected = _entries[index].action;
			if (selected && selected->isEnabled()) selected->trigger();
			if (popupGuard) popupGuard->hideMenu();
		});
	}

	bool isEnabled() const override { return !_entries.empty(); }
	not_null<QAction*> action() const override { return _action; }
	int contentHeight() const override { return style::ConvertScale(48); }

	void handleKeyPress(not_null<QKeyEvent*> event) override {
		if (event->key() == Qt::Key_Left || event->key() == Qt::Key_Right) {
			_hovered = (std::max(_hovered, 0) + int(_entries.size())
				+ (event->key() == Qt::Key_Right ? 1 : -1)) % int(_entries.size());
			_action->setText(_entries[_hovered].action ? _entries[_hovered].action->text() : QString());
			setAccessibleName(_action->text());
			update();
			event->accept();
		} else if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
			setClicked(Ui::Menu::TriggeredSource::Keyboard);
			event->accept();
		}
	}

protected:
	void paintEvent(QPaintEvent *) override {
		auto painter = QPainter(this);
		painter.fillRect(rect(), _style.itemBg);
		for (auto i = 0; i != int(_entries.size()); ++i) {
			const auto area = QRect(i * width() / int(_entries.size()), 0,
				(i + 1) * width() / int(_entries.size()) - i * width() / int(_entries.size()), height());
			if (isSelected() && i == _hovered) {
				Ui::Menu::PaintItemSurface(painter, _style, area, true);
			}
			_entries[i].icon->paintInCenter(painter, area);
		}
	}
	void mouseMoveEvent(QMouseEvent *event) override {
		_hovered = indexAt(event->pos());
		if (_hovered >= 0 && _entries[_hovered].action) setToolTip(_entries[_hovered].action->text());
		update();
		ItemBase::mouseMoveEvent(event);
	}
	void mousePressEvent(QMouseEvent *event) override {
		_pressed = event->button() == Qt::LeftButton ? indexAt(event->pos()) : -1;
		_hovered = _pressed;
		update();
		event->accept();
	}
	void mouseReleaseEvent(QMouseEvent *event) override {
		const auto index = indexAt(event->pos());
		const auto trigger = event->button() == Qt::LeftButton && index >= 0 && index == _pressed;
		_pressed = -1;
		_hovered = index;
		event->accept();
		if (trigger) setClicked();
	}

private:
	int indexAt(QPoint point) const {
		return rect().contains(point) && width() > 0
			? std::min(int(_entries.size()) - 1, point.x() * int(_entries.size()) / width()) : -1;
	}
	not_null<QAction*> _action;
	const style::Menu &_style;
	std::vector<QuickAction> _entries;
	int _hovered = 0;
	int _pressed = -1;
};

}

void AddQuickMessageActions(Ui::PopupMenu *menu) {
	Expects(menu != nullptr);
	struct Entry {
		std::vector<QString> labels;
		const style::icon *icon;
	};
	const auto entries = std::vector<Entry>{
		{ {}, nullptr },
		{ { tr::lng_context_reply_msg(tr::now) }, &st::menuIconReply },
		{ { tr::lng_context_copy_text(tr::now), tr::lng_context_copy_selected(tr::now), tr::lng_context_copy_image(tr::now) }, &st::menuIconCopy },
		{ { tr::lng_context_forward_msg(tr::now) }, &st::menuIconForward },
		{ { tr::lng_context_edit_msg(tr::now) }, &st::menuIconEdit },
		{ { tr::lng_context_delete_msg(tr::now) }, &st::menuIconDelete },
		{ { tr::lng_context_pin_msg(tr::now), tr::lng_context_unpin_msg(tr::now) }, &st::menuIconPin },
		{ { tr::lng_context_select_msg(tr::now) }, &st::menuIconSelect },
	};
	auto selected = std::vector<QuickAction>();
	for (auto slot = 0; slot != 5; ++slot) {
		const auto id = QuickActionSlot(slot);
		if (!id) continue;
		for (const auto action : menu->actions()) {
			if (!action->isEnabled() || action->isSeparator() || action->menu()) continue;
			if (ranges::contains(entries[id].labels, action->text())
				&& !ranges::any_of(selected, [&](const QuickAction &one) { return one.action == action.get(); })) {
				selected.push_back({ action.get(), action->text() == tr::lng_context_unpin_msg(tr::now)
					? &st::menuIconUnpin : entries[id].icon });
				break;
			}
		}
	}
	if (!selected.empty()) menu->insertAction(0, base::make_unique_q<QuickActionRow>(menu, std::move(selected)));
}

}
