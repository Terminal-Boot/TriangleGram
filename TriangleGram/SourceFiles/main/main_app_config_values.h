#pragma once

namespace Main {
class Session;
}

namespace AppConfig {

[[nodiscard]] std::optional<QString> FragmentLink(not_null<Main::Session*>);

}
