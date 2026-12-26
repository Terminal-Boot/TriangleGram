#pragma once

namespace Spelling::Helper {

[[nodiscard]] bool IsContextMenuTop(
	not_null<QMenu*> menu,
	QPoint mousePosition);

}
