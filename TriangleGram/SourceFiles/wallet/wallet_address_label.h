#pragma once

#include "base/object_ptr.h"

namespace style {
struct FlatLabel;
}

namespace Ui {
class FlatLabel;
}

namespace Wallet {

[[nodiscard]] object_ptr<Ui::FlatLabel> MakeAddressLabel(
	not_null<QWidget*> parent,
	const QString &address,
	const style::FlatLabel &st,
	Fn<void()> clicked);

}
