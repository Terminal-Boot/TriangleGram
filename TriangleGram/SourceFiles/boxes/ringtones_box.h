#pragma once

#include "ui/layers/generic_box.h"

namespace Data {
struct NotifySound;
enum class DefaultNotify : uint8_t;
struct VolumeController;
}

namespace Main {
class Session;
}

namespace Ui {
class GenericBox;
}

[[nodiscard]] QString ExtractRingtoneName(not_null<DocumentData*> document);

void RingtonesBox(
	not_null<Ui::GenericBox*> box,
	not_null<Main::Session*> session,
	Data::NotifySound selected,
	Fn<void(Data::NotifySound)> save,
	Data::VolumeController volumeController);
