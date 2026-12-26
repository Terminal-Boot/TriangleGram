#pragma once

#include "ui/widgets/buttons.h"
#include "ui/text/text.h"

namespace style {
struct SideBarButton;
}

namespace Ui {

class RippleAnimation;

[[nodiscard]] QImage SideBarLockIcon(const style::color &fg);

class SideBarButton final : public Ui::RippleButton {
public:
	SideBarButton(
		not_null<QWidget*> parent,
		const TextWithEntities &title,
		const style::SideBarButton &st,
		Text::MarkedContext context = {},
		Fn<bool()> paused = nullptr);

	void setActive(bool active);
	void setBadge(const QString &badge, bool muted);
	void setIconOverride(
		const style::icon *iconOverride,
		const style::icon *iconOverrideActive = nullptr);
	void setLocked(bool locked);
	void setShowIcon(bool shown);
	void setShowText(bool shown);

	int resizeGetHeight(int newWidth) override;

	[[nodiscard]] bool locked() const;

	QString accessibilityName() override {
		return !_badge.isEmpty()
			? u"%1 (%2)"_q.arg(_text.toString(), _badge.toString())
			: _text.toString();
	}
	AccessibilityState accessibilityState() const override;

private:
	void paintEvent(QPaintEvent *e) override;

	[[nodiscard]] const style::icon &computeIcon() const;
	[[nodiscard]] int iconLeft() const;
	[[nodiscard]] int iconTop() const;
	void validateIconCache();
	void validateLockIconCache();

	const style::SideBarButton &_st;
	const style::icon *_iconOverride = nullptr;
	const style::icon *_iconOverrideActive = nullptr;
	Ui::Text::String _text;
	Ui::Text::String _badge;
	QImage _iconCache;
	QImage _iconCacheActive;
	int _iconCacheBadgeWidth = 0;
	bool _active = false;
	bool _badgeMuted = false;
	bool _showIcon = true;
	bool _showText = true;

	Fn<bool()> _paused;
	Text::MarkedContext _context;

	struct {
		bool locked = false;
		QImage iconCache;
		QImage iconCacheActive;
	} _lock;

};

}
