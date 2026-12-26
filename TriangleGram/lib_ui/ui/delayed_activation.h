#pragma once

namespace Ui {

void ActivateWindow(not_null<QWidget*> widget);
void ActivateWindowDelayed(not_null<QWidget*> widget);
void PreventDelayedActivation();
void KeepDelayedActivationPaused(bool keep);

}
