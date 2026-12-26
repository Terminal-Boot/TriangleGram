#pragma once

namespace Main {
class Session;
}

namespace Ui {
class VerticalLayout;
}

namespace Data {

enum class DefaultNotify : uint8_t;
class Thread;

struct VolumeController {
	Fn<ushort()> volume = nullptr;
	Fn<void(ushort)> saveVolume = nullptr;
};

[[nodiscard]] VolumeController DefaultRingtonesVolumeController(
	not_null<Main::Session*> session,
	Data::DefaultNotify defaultNotify);

[[nodiscard]] VolumeController ThreadRingtonesVolumeController(
	not_null<Data::Thread*> thread);

}

namespace Ui {

void AddRingtonesVolumeSlider(
	not_null<Ui::VerticalLayout*> container,
	rpl::producer<bool> toggleOn,
	rpl::producer<QString> subtitle,
	Data::VolumeController volumeController);

}
