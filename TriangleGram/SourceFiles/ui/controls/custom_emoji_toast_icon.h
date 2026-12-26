#pragma once

#include "base/object_ptr.h"

namespace Main {
class Session;
}

namespace Ui {
class RpWidget;
}

namespace Ui {

[[nodiscard]] object_ptr<RpWidget> MakeCustomEmojiToastIcon(
	not_null<Main::Session*> session,
	DocumentId emojiId,
	QSize size);

}
