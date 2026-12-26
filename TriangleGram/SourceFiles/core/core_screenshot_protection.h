#pragma once

#include "base/weak_ptr.h"

#include <QtWidgets/QWidget>

namespace Core {

class ScreenshotProtection final : public base::has_weak_ptr {
public:
	ScreenshotProtection();
	~ScreenshotProtection();

	void addContentReason(
		not_null<QWidget*> window,
		rpl::producer<bool> active,
		rpl::lifetime &lifetime);

	void addAmbientReason(
		not_null<QWidget*> window,
		rpl::producer<bool> active,
		rpl::lifetime &lifetime);

private:
	void addReason(
		not_null<QWidget*> window,
		rpl::producer<bool> active,
		rpl::lifetime &lifetime);
	void refresh();
	void apply(not_null<QWidget*> window, bool force = false);
	[[nodiscard]] bool activeFor(not_null<QWidget*> window) const;

	struct Reason {
		QPointer<QWidget> window;
		bool active = false;
	};
	struct Applied {
		QPointer<QWidget> window;
		bool enabled = false;
	};
	base::flat_map<uint64, Reason> _reasons;
	uint64 _lastReasonId = 0;
	base::flat_map<not_null<QWidget*>, Applied> _applied;

};

}
