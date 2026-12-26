#pragma once

namespace Platform::ConfirmQuit {

[[nodiscard]] bool RunModal(QString text);
[[nodiscard]] QString QuitKeysString();

}
