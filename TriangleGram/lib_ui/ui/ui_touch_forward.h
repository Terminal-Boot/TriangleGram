#pragma once

#include "base/basic_types.h"
#include "base/flat_map.h"

#include <QtCore/QPointer>

class QTouchEvent;
class QWidget;

namespace Ui {

class TouchForward final {
public:
	bool handle(not_null<QWidget*> window, not_null<QTouchEvent*> event);

private:
	base::flat_map<int, QPointer<QWidget>> _taken;

};

}
