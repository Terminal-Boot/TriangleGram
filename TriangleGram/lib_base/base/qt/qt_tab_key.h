#pragma once

class QWidget;

namespace base {

bool FocusNextPrevChildBlocked(not_null<QWidget*> widget, bool next);

void DisableTabKey(QWidget *widget);

}
