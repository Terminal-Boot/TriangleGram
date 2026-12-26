#include "ui/accessible/ui_accessible_widget.h"

#include "base/debug_log.h"
#include "base/integration.h"
#include "base/timer.h"
#include "ui/accessible/ui_accessible_item.h"
#include "ui/rp_widget.h"
#include "ui/screen_reader_mode.h"

#include <algorithm>

namespace Ui::Accessible {
namespace {

constexpr auto kCleanupDelay = 5 * crl::time(1000);

class FocusManager final {
public:
	FocusManager();

	void registerWidget(not_null<RpWidget*> widget);

private:
	void cleanup();

	std::vector<QPointer<RpWidget>> _widgets;
	base::Timer _cleanupTimer;
	bool _active = false;

	rpl::lifetime _lifetime;

};

FocusManager::FocusManager() : _cleanupTimer([=] { cleanup(); }) {
	Ui::ScreenReaderModeActiveValue(
	) | rpl::on_next([=](bool active) {
		_active = active;
		LOG(("Screen Reader: %1").arg(active ? "active" : "inactive"));

		cleanup();
		for (const auto &widget : _widgets) {
			widget->setFocusPolicy(active
				? widget->accessibilityFocusPolicy()
				: Qt::NoFocus);
		}
	}, _lifetime);
}

void FocusManager::registerWidget(not_null<RpWidget*> widget) {
	const auto policy = widget->accessibilityFocusPolicy();
	if (policy == Qt::NoFocus) {
		return;
	} else if (_active) {
		widget->setFocusPolicy(policy);
	}
	_widgets.push_back(widget.get());
	if (!_cleanupTimer.isActive()) {
		_cleanupTimer.callOnce(kCleanupDelay);
	}
}

void FocusManager::cleanup() {
	_widgets.erase(
		ranges::remove_if(
			_widgets,
			[](const QPointer<RpWidget> &widget) { return !widget; }),
		end(_widgets));
}

[[nodiscard]] FocusManager &Manager() {
	static FocusManager Instance;
	return Instance;
}

}

Widget::Widget(not_null<RpWidget*> widget) : QAccessibleWidget(widget) {
	Manager().registerWidget(widget);
}

not_null<RpWidget*> Widget::rp() const {
	return static_cast<RpWidget*>(widget());
}


void *Widget::interface_cast(QAccessible::InterfaceType type) {
	if (type == QAccessible::SelectionInterface
		&& rp()->accessibilitySelectionList()) {
		return static_cast<QAccessibleSelectionInterface*>(this);
	}
	if (type == QAccessible::AttributesInterface
		&& rp()->accessibilityOrientation().has_value()) {
		return static_cast<QAccessibleAttributesInterface*>(this);
	}
	return QAccessibleWidget::interface_cast(type);
}


QAccessible::Role Widget::role() const {
	return rp()->accessibilityRole();
}

QAccessible::State Widget::state() const {
	auto result = QAccessibleWidget::state();
	rp()->accessibilityState().writeTo(result);
	return result;
}


QString Widget::text(QAccessible::Text t) const {
	const auto result = QAccessibleWidget::text(t);
	if (!result.isEmpty()) {
		return result;
	}
	switch (t) {
	case QAccessible::Name: {
		return rp()->accessibilityName();
	}
	case QAccessible::Description: {
		return rp()->accessibilityDescription();
	}
	case QAccessible::Value: {
		return rp()->accessibilityValue();
	}
	}
	return result;
}


int Widget::childCount() const {
	const auto count = rp()->accessibilityChildCount();
	if (count >= 0) {
		return count;
	}
	const auto widgets = rp()->accessibilityChildWidgets();
	if (!widgets.empty()) {
		return int(widgets.size());
	}
	return QAccessibleWidget::childCount();
}

QAccessibleInterface* Widget::child(int index) const {
	if (index < 0) {
		return nullptr;
	}
	if (const auto customInterface = rp()->accessibilityChildInterface(index)) {
		return customInterface;
	}
	const auto widgets = rp()->accessibilityChildWidgets();
	if (!widgets.empty()) {
		return (index < int(widgets.size()))
			? QAccessible::queryAccessibleInterface(widgets[index].get())
			: nullptr;
	}
	return QAccessibleWidget::child(index);
}

int Widget::indexOfChild(const QAccessibleInterface* child) const {
	if (const auto item = dynamic_cast<const Ui::Accessible::Item*>(child)) {
		return item->currentIndex();
	}
	if (child) {
		const auto widgets = rp()->accessibilityChildWidgets();
		if (!widgets.empty()) {
			const auto object = child->object();
			for (auto i = 0; i != int(widgets.size()); ++i) {
				if (widgets[i].get() == object) {
					return i;
				}
			}
			return -1;
		}
	}
	return QAccessibleWidget::indexOfChild(child);
}

QAccessibleInterface* Widget::childAt(int x, int y) const {
	const auto count = rp()->accessibilityChildCount();
	if (count >= 0) {
		const QPoint p(x, y);
		for (int i = 0; i < count; ++i) {
			if (const auto iface = rp()->accessibilityChildInterface(i)) {
				if (iface->rect().contains(p)) {
					return iface;
				}
			}
		}
		return nullptr;
	}
	return QAccessibleWidget::childAt(x, y);
}

QAccessibleInterface* Widget::focusChild() const {
	static thread_local int ReentrancyDepth = 0;
	if (ReentrancyDepth > 0) {
		return nullptr;
	}
	++ReentrancyDepth;
	struct Guard { ~Guard() { --ReentrancyDepth; } } guard;

	const auto count = rp()->accessibilityChildCount();
	if (count >= 0 && widget()->hasFocus()) {
		for (int i = 0; i < count; ++i) {
			if (const auto iface = rp()->accessibilityChildInterface(i)) {
				const auto s = iface->state();
				if (s.focused || s.active) {
					return iface;
				}
			}
		}
	}

	if (rp()->accessibilitySelectionList()
		&& widget()->hasFocus()) {
		if (const auto selected = selectedItem(0)) {
			return selected;
		}
	}

	if (count < 0) {
		return QAccessibleWidget::focusChild();
	}

	return nullptr;
}


QAccessibleInterface* Widget::parent() const {
	if (const auto parentRp = rp()->accessibilityParent()) {
		if (auto iface = QAccessible::queryAccessibleInterface(parentRp)) {
			return iface;
		}
	}
	return QAccessibleWidget::parent();
}


QStringList Widget::actionNames() const {
	return QAccessibleWidget::actionNames()
		+ rp()->accessibilityActionNames();
}

void Widget::doAction(const QString &actionName) {
	if (actionName == QAccessibleActionInterface::setFocusAction()
		&& rp()->accessibilitySelectionList()) {
		if (const auto selected = selectedItem(0)) {
			if (const auto widget = qobject_cast<QWidget*>(selected->object())) {
				widget->setFocus(Qt::OtherFocusReason);
				return;
			}
		}
	}
	QAccessibleWidget::doAction(actionName);
	base::Integration::Instance().enterFromEventLoop([&] {
		rp()->accessibilityDoAction(actionName);
	});
}


namespace {

[[nodiscard]] bool IsSelectionItemRole(QAccessible::Role role) {
	return (role == QAccessible::ListItem)
		|| (role == QAccessible::PageTab);
}

}

int Widget::selectedItemCount() const {
	return int(selectedItems().size());
}

QList<QAccessibleInterface*> Widget::selectedItems() const {
	auto result = QList<QAccessibleInterface*>();
	const auto count = childCount();
	for (auto i = 0; i != count; ++i) {
		const auto item = child(i);
		if (item
			&& IsSelectionItemRole(item->role())
			&& item->state().selected) {
			result.append(item);
		}
	}
	return result;
}

QAccessibleInterface *Widget::selectedItem(int selectionIndex) const {
	return selectedItems().value(selectionIndex, nullptr);
}

bool Widget::isSelected(QAccessibleInterface *childItem) const {
	return childItem
		&& indexOfChild(childItem) >= 0
		&& IsSelectionItemRole(childItem->role())
		&& childItem->state().selected;
}

bool Widget::select(QAccessibleInterface *childItem) {
	if (!childItem
		|| indexOfChild(childItem) < 0
		|| !IsSelectionItemRole(childItem->role())
		|| childItem->state().disabled
		|| !childItem->state().selectable) {
		return false;
	}
	if (const auto actions = childItem->actionInterface()) {
		actions->doAction(QAccessibleActionInterface::pressAction());
		return true;
	}
	return false;
}

bool Widget::unselect(QAccessibleInterface*) {
	return false;
}

bool Widget::selectAll() {
	return false;
}

bool Widget::clear() {
	return false;
}


QList<QAccessible::Attribute> Widget::attributeKeys() const {
	auto result = QList<QAccessible::Attribute>();
	if (rp()->accessibilityOrientation().has_value()) {
		result.append(QAccessible::Attribute::Orientation);
	}
	return result;
}

QVariant Widget::attributeValue(QAccessible::Attribute key) const {
	if (key == QAccessible::Attribute::Orientation) {
		if (const auto orientation = rp()->accessibilityOrientation()) {
			return int(*orientation);
		}
	}
	return QVariant();
}

}
