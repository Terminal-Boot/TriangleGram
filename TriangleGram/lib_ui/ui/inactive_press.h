#pragma once

namespace Ui {

void MarkInactivePress(not_null<QWidget*> widget, bool was);
[[nodiscard]] bool WasInactivePress(not_null<QWidget*> widget);

}
