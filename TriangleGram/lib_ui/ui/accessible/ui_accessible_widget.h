#pragma once

#include <QAccessibleWidget>

namespace Ui {
class RpWidget;
}

namespace Ui::Accessible {

class Widget
	: public QAccessibleWidget
	, public QAccessibleSelectionInterface
	, public QAccessibleAttributesInterface {
public:
	explicit Widget(not_null<RpWidget*> widget);

	[[nodiscard]] not_null<RpWidget*> rp() const;

	void *interface_cast(QAccessible::InterfaceType type) override;

	QAccessible::Role role() const override;
	QAccessible::State state() const override;

	QString text(QAccessible::Text t) const override;

	int childCount() const override;
	QAccessibleInterface* child(int index) const override;
	int indexOfChild(const QAccessibleInterface* child) const override;
	QAccessibleInterface* childAt(int x, int y) const override;
	QAccessibleInterface* focusChild() const override;

	QAccessibleInterface* parent() const override;

	QStringList actionNames() const override;
	void doAction(const QString &actionName) override;

	int selectedItemCount() const override;
	QList<QAccessibleInterface*> selectedItems() const override;
	QAccessibleInterface *selectedItem(int selectionIndex) const override;
	bool isSelected(QAccessibleInterface *childItem) const override;
	bool select(QAccessibleInterface *childItem) override;
	bool unselect(QAccessibleInterface *childItem) override;
	bool selectAll() override;
	bool clear() override;

	QList<QAccessible::Attribute> attributeKeys() const override;
	QVariant attributeValue(QAccessible::Attribute key) const override;

};

}
