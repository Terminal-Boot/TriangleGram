#pragma once

template <typename Object>
class object_ptr;

namespace Main {
class Session;
}

namespace Ui {
class RpWidget;
}

namespace Settings {

[[nodiscard]] object_ptr<Ui::RpWidget> CreateValidateGoodIcon(
	not_null<Main::Session*> session);

}

