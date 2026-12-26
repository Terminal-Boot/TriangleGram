#pragma once

namespace base::Platform {

void RunWithXdgActivationToken(Fn<void(QString)> callback);
QString XdgActivationToken();

}
