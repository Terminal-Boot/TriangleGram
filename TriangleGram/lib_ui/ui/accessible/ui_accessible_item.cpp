#include "ui/accessible/ui_accessible_item.h"

#include "ui/rp_widget.h"
#include "base/algorithm.h"

#include <crl/crl_on_main.h>

namespace Ui::Accessible {
namespace {

[[nodiscard]] std::vector<QAccessible::Id> &Retired() {
	static auto result = std::vector<QAccessible::Id>();
	return result;
}

}

void Retire(QAccessible::Id id) {
	if (!id) {
		return;
	}
	auto &list = Retired();
	const auto schedule = list.empty();
	list.push_back(id);
	if (schedule) {
		crl::on_main([] {
			for (const auto id : base::take(Retired())) {
				QAccessible::deleteAccessibleInterface(id);
			}
		});
	}
}

Item::Item(not_null<RpWidget*> parent, int index)
: _parent(parent)
, _index(index)
, _identity(parent->accessibilityChildIdentity(index)) {
}

int Item::currentIndex() const {
	const auto parent = _parent.get();
	if (!parent) {
		return -1;
	}
	if (!_identity) {
		return _index;
	}
	const auto count = parent->accessibilityChildCount();
	if (_index >= 0
		&& (count < 0 || _index < count)
		&& parent->accessibilityChildIdentity(_index) == _identity) {
		return _index;
	}
	_index = parent->accessibilityChildIndexByIdentity(_identity);
	return _index;
}

bool Item::isValid() const {
	const auto parent = _parent.get();
	if (!parent || !parent->isVisible()) {
		return false;
	}
	const auto index = currentIndex();
	if (index < 0) {
		return false;
	}
	const auto count = parent->accessibilityChildCount();
	return count < 0 || index < count;
}

QObject *Item::object() const {
	return nullptr;
}

QWindow *Item::window() const {
	const auto parent = _parent.get();
	const auto w = parent ? parent->window() : nullptr;
	return w ? w->windowHandle() : nullptr;
}

QAccessible::Role Item::role() const {
	const auto parent = _parent.get();
	const auto index = parent ? currentIndex() : -1;
	return (index >= 0)
		? parent->accessibilityChildRoleAt(index)
		: parent
		? parent->accessibilityChildRole()
		: QAccessible::Role();
}

QAccessible::State Item::state() const {
	const auto parent = _parent.get();
	const auto index = parent ? currentIndex() : -1;
	return (index >= 0)
		? parent->accessibilityChildState(index)
		: QAccessible::State();
}

QString Item::text(QAccessible::Text t) const {
	const auto parent = _parent.get();
	const auto index = parent ? currentIndex() : -1;
	if (index < 0) {
		return {};
	}
	switch (t) {
	case QAccessible::Name:
		return parent->accessibilityChildName(index);
	case QAccessible::Description:
		return parent->accessibilityChildDescription(index);
	case QAccessible::Value:
		return parent->accessibilityChildValue(index);
	}
	return QString();
}

void Item::setText(QAccessible::Text t, const QString &text) {
}

QRect Item::rect() const {
	const auto parent = _parent.get();
	const auto index = parent ? currentIndex() : -1;
	if (index < 0) {
		return {};
	}
	const auto local = parent->accessibilityChildRect(index);
	if (local.isEmpty()) {
		return {};
	}
	return QRect(parent->mapToGlobal(local.topLeft()), local.size());
}

int Item::childCount() const {
	const auto parent = _parent.get();
	const auto index = parent ? currentIndex() : -1;
	if (index < 0) {
		return 0;
	}
	return parent->accessibilityChildColumnCount(index);
}

QAccessibleInterface *Item::child(int index) const {
	const auto parent = _parent.get();
	const auto current = parent ? currentIndex() : -1;
	const auto columns = (current >= 0)
		? parent->accessibilityChildColumnCount(current)
		: 0;
	if (index < 0 || index >= columns) {
		return nullptr;
	}
	if (!_subitems) {
		_subitems = std::make_unique<SubItems>();
	}
	auto &ids = _subitems->list;
	if (!_identity && _subitemsIndex != current) {
		ids.clear();
	}
	_subitemsIndex = current;
	if (int(ids.size()) != columns) {
		ids.resize(columns);
	}
	if (!ids[index]) {
		ids[index] = UniqueId(
			QAccessible::registerAccessibleInterface(
				new SubItem(parent, current, index, _identity)));
	}
	return ids[index].get();
}

int Item::indexOfChild(const QAccessibleInterface *child) const {
	if (const auto subItem = dynamic_cast<const SubItem*>(child)) {
		const auto mine = _identity
			? (subItem->identity() == _identity)
			: (subItem->row() == currentIndex());
		if (mine) {
			return subItem->column();
		}
	}
	return -1;
}

QAccessibleInterface *Item::childAt(int x, int y) const {
	return nullptr;
}

QAccessibleInterface *Item::parent() const {
	return QAccessible::queryAccessibleInterface(_parent.get());
}

void *Item::interface_cast(QAccessible::InterfaceType type) {
	if (type == QAccessible::ActionInterface) {
		const auto parent = _parent.get();
		const auto index = parent ? currentIndex() : -1;
		if (index >= 0
			&& parent->accessibilityChildSupportsActions(index)) {
			return static_cast<QAccessibleActionInterface*>(this);
		}
	}
	return nullptr;
}

QStringList Item::actionNames() const {
	const auto parent = _parent.get();
	const auto index = parent ? currentIndex() : -1;
	if (index < 0 || !parent->accessibilityChildSupportsActions(index)) {
		return {};
	}
	const auto childState = parent->accessibilityChildState(index);
	auto names = QStringList{ QAccessibleActionInterface::pressAction() };
	if (childState.focusable) {
		names.append(QAccessibleActionInterface::setFocusAction());
	}
	if (childState.selectable) {
		names.append(QAccessibleActionInterface::toggleAction());
	}
	if (childState.expandable) {
		names.append(QAccessibleActionInterface::showMenuAction());
	}
	return names;
}

void Item::doAction(const QString &actionName) {
	const auto parent = _parent.get();
	if (!parent) {
		return;
	}
	const auto identity = _identity;
	if (actionName == QAccessibleActionInterface::setFocusAction()
		|| actionName == QAccessibleActionInterface::toggleAction()) {
		parent->accessibilityChildSetFocus(identity);
	} else if (actionName == QAccessibleActionInterface::pressAction()) {
		parent->accessibilityChildActivate(identity);
	} else if (actionName == QAccessibleActionInterface::showMenuAction()) {
		parent->accessibilityChildShowMenu(identity);
	}
}

QStringList Item::keyBindingsForAction(const QString &actionName) const {
	return {};
}

SubItem::SubItem(
	not_null<RpWidget*> parent,
	int row,
	int column,
	quintptr identity)
: _parent(parent)
, _row(row)
, _column(column)
, _identity(identity) {
}

int SubItem::currentRow() const {
	const auto parent = _parent.get();
	if (!parent) {
		return -1;
	}
	if (!_identity) {
		return _row;
	}
	const auto count = parent->accessibilityChildCount();
	if (_row >= 0
		&& (count < 0 || _row < count)
		&& parent->accessibilityChildIdentity(_row) == _identity) {
		return _row;
	}
	_row = parent->accessibilityChildIndexByIdentity(_identity);
	return _row;
}

bool SubItem::isValid() const {
	const auto parent = _parent.get();
	if (_column < 0 || !parent || !parent->isVisible()) {
		return false;
	}
	const auto row = currentRow();
	if (row < 0) {
		return false;
	}
	const auto count = parent->accessibilityChildCount();
	const auto columns = parent->accessibilityChildColumnCount(row);
	return (count < 0 || row < count) && _column < columns;
}

QObject *SubItem::object() const {
	return nullptr;
}

QWindow *SubItem::window() const {
	const auto parent = _parent.get();
	const auto w = parent ? parent->window() : nullptr;
	return w ? w->windowHandle() : nullptr;
}

QAccessible::Role SubItem::role() const {
	const auto parent = _parent.get();
	return parent
		? parent->accessibilityChildSubItemRole()
		: QAccessible::Role();
}

QAccessible::State SubItem::state() const {
	return {};
}

QString SubItem::text(QAccessible::Text t) const {
	const auto parent = _parent.get();
	const auto row = parent ? currentRow() : -1;
	if (row < 0 || _column < 0) {
		return {};
	}
	switch (t) {
	case QAccessible::Name:
		return parent->accessibilityChildSubItemName(row, _column);
	case QAccessible::Value:
		return parent->accessibilityChildSubItemValue(row, _column);
	}
	return {};
}

void SubItem::setText(QAccessible::Text t, const QString &text) {
}

QRect SubItem::rect() const {
	const auto parent = _parent.get();
	const auto row = parent ? currentRow() : -1;
	if (row < 0) {
		return QRect();
	}
	const auto local = parent->accessibilityChildRect(row);
	if (local.isEmpty()) {
		return QRect();
	}
	return QRect(parent->mapToGlobal(local.topLeft()), local.size());
}

int SubItem::childCount() const {
	return 0;
}

QAccessibleInterface *SubItem::child(int index) const {
	return nullptr;
}

int SubItem::indexOfChild(const QAccessibleInterface *child) const {
	return -1;
}

QAccessibleInterface *SubItem::childAt(int x, int y) const {
	return nullptr;
}

QAccessibleInterface *SubItem::parent() const {
	const auto parent = _parent.get();
	if (!parent) {
		return nullptr;
	}
	const auto iface = QAccessible::queryAccessibleInterface(parent);
	const auto row = currentRow();
	if (iface && row >= 0 && row < iface->childCount()) {
		return iface->child(row);
	}
	return iface;
}

}
