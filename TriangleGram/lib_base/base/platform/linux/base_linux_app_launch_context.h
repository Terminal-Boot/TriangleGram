#pragma once

namespace gi::repository::Gio {
class AppLaunchContext;
}

namespace base::Platform {

gi::repository::Gio::AppLaunchContext AppLaunchContext();

}
