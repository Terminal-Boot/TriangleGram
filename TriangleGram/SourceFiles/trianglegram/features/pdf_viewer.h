#pragma once

namespace Window {
class SessionController;
}

namespace TriangleGram::PdfViewer {

bool Supported();
void Show(not_null<Window::SessionController*> controller, const QString &path, const QString &title);

}
