#pragma once

namespace Data {
class Session;
struct DrawToReplyRequest;
}

namespace Window {
class SessionController;
}

namespace HistoryView {

[[nodiscard]] QImage ResolveDrawToReplyImage(
	not_null<Data::Session*> data,
	const Data::DrawToReplyRequest &request);

void OpenDrawToReplyEditor(
	not_null<Window::SessionController*> controller,
	QImage image,
	Fn<void(QImage &&)> done);

}
