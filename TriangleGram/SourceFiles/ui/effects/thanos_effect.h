#pragma once

#include "base/unique_qptr.h"
#include "base/weak_ptr.h"
#include "ui/effects/animations.h"

#include <QImage>

namespace Ui {
class RpWidget;
class RpWidgetWrap;
}

namespace Ui {

class ThanosEffectRenderer;

class ThanosEffect final : public base::has_weak_ptr {
public:
	explicit ThanosEffect(not_null<QWidget*> parent);
	~ThanosEffect();

	void addItem(QImage snapshot, QRect rect);

	[[nodiscard]] bool animating() const;

	[[nodiscard]] rpl::producer<> allDone() const;
	[[nodiscard]] static bool FailedOnce();

	void setGeometry(QRect rect);
	void raise();

	[[nodiscard]] static bool Supported();
	[[nodiscard]] static bool WindowVisible(QWidget *window);
	static void WarmUp();

private:
	void ensureSurface();
	void showSurface();
	void hideSurface();
	void finishNow();
	[[nodiscard]] QWidget *surfaceWidget() const;

	const not_null<QWidget*> _parent;

	std::unique_ptr<RpWidgetWrap> _surface;
	ThanosEffectRenderer *_renderer = nullptr;
	bool _shown = false;

	Ui::Animations::Basic _animation;

	rpl::event_stream<> _allDone;
	rpl::lifetime _lifetime;

};

}
