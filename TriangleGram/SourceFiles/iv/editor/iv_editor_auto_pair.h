#pragma once

class QKeyEvent;

namespace Ui {
class InputField;
}

namespace Iv::Editor {

[[nodiscard]] bool HandleAutoPairKey(
	not_null<Ui::InputField*> field,
	not_null<QKeyEvent*> e);

}
