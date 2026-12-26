#pragma once

namespace Window {
class SessionController;
}
namespace Api {
struct SendAction;
}

namespace TriangleGram::RoundVideo {

void ShowForPath(not_null<Window::SessionController*> controller, const QString &path, Api::SendAction action);

}
