#pragma once

namespace Ui {
class RpWidget;
}

namespace Ui::Animations {

using Widgets = std::vector<not_null<Ui::RpWidget*>>;

void ShowWidgets(const Widgets &targets);
void HideWidgets(const Widgets &targets);

}
