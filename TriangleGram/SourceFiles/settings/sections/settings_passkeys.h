#pragma once

#include "settings/settings_type.h"

namespace Ui {
class GenericBox;
}

namespace Main {
class Session;
}

namespace Settings {

void PasskeysNoneBox(
	not_null<Ui::GenericBox*> box,
	not_null<::Main::Session*> session);

Type PasskeysId();

}
