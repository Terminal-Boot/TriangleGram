#include "trianglegram/features/pdf_viewer.h"

#include "base/weak_ptr.h"
#include "core/file_utilities.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include <QtCore/QFileInfo>
#include <QtCore/QBuffer>
#include <QtGui/QImageReader>
#include <atomic>
#include <cmath>

#ifdef Q_OS_WIN
#include "base/platform/win/base_windows_winrt.h"
#include <winrt/Windows.Data.Pdf.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#endif

namespace TriangleGram::PdfViewer {
namespace {

struct PageResult {
	int count = 0;
	QImage image;
};

#ifdef Q_OS_WIN
QByteArray ReadRenderedStream(
		const winrt::Windows::Storage::Streams::IRandomAccessStream &stream,
		uint64_t limit) {
	const auto length = stream.Size();
	if (!length || length > limit) return {};
	auto reader = winrt::Windows::Storage::Streams::DataReader(stream.GetInputStreamAt(0));
	if (reader.LoadAsync(uint32_t(length)).get() != length) return {};
	auto bytes = QByteArray(int(length), Qt::Uninitialized);
	const auto begin = reinterpret_cast<uint8_t*>(bytes.data());
	reader.ReadBytes(winrt::array_view<uint8_t>(begin, begin + bytes.size()));
	return bytes;
}

QSize RenderedSize(QByteArray &bytes) {
	auto buffer = QBuffer(&bytes);
	if (!buffer.open(QIODevice::ReadOnly)) return {};
	return QImageReader(&buffer).size();
}

void RenderPage(const QString &path, int index,
		std::shared_ptr<std::atomic<bool>> closed, Fn<void(PageResult)> done) {
	crl::async([=] {
		auto result = PageResult();
		base::WinRT::Try([&] {
			base::WinRT::Try([] { winrt::init_apartment(); });
			if (closed->load()) return;
			const auto file = winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(
				winrt::hstring(QDir::toNativeSeparators(path).toStdWString())).get();
			const auto document = winrt::Windows::Data::Pdf::PdfDocument::LoadFromFileAsync(file).get();
			const auto count = document.PageCount();
			if (!count || count > 10000 || index < 0 || uint32_t(index) >= count || closed->load()) return;
			result.count = int(count);
			const auto page = document.GetPage(uint32_t(index));
			const auto size = page.Size();
			if (!std::isfinite(size.Width) || !std::isfinite(size.Height)
				|| size.Width <= 0. || size.Height <= 0.) return;
			auto probeOptions = winrt::Windows::Data::Pdf::PdfPageRenderOptions();
			probeOptions.DestinationWidth(128);
			probeOptions.DestinationHeight(128);
			auto probe = winrt::Windows::Storage::Streams::InMemoryRandomAccessStream();
			page.RenderToStreamAsync(probe, probeOptions).get();
			auto probeBytes = ReadRenderedStream(probe, 256 * 1024);
			const auto probeSize = RenderedSize(probeBytes);
			if (probeSize.isEmpty() || probeSize.width() > 1024 || probeSize.height() > 1024 || closed->load()) return;
			const auto pixelsPerDip = std::max(probeSize.width() + 1, probeSize.height() + 1) / 128.;
			const auto scale = std::min(2048. / size.Width, 4096. / size.Height) / pixelsPerDip;
			const auto width = uint32_t(std::max(1., std::floor(size.Width * scale)));
			const auto height = uint32_t(std::max(1., std::floor(size.Height * scale)));
			auto options = winrt::Windows::Data::Pdf::PdfPageRenderOptions();
			options.DestinationWidth(width);
			options.DestinationHeight(height);
			auto stream = winrt::Windows::Storage::Streams::InMemoryRandomAccessStream();
			if (closed->load()) return;
			page.RenderToStreamAsync(stream, options).get();
			auto bytes = ReadRenderedStream(stream, 32 * 1024 * 1024);
			const auto rendered = RenderedSize(bytes);
			if (rendered.isEmpty() || rendered.width() > 2048 || rendered.height() > 4096 || closed->load()) return;
			result.image = QImage::fromData(bytes);
			page.Close();
		});
		if (!closed->load()) crl::on_main([done, result = std::move(result)]() mutable { done(std::move(result)); });
	});
}
#endif

}

bool Supported() {
#ifdef Q_OS_WIN
	return true;
#else
	return false;
#endif
}

void Show(not_null<Window::SessionController*> controller, const QString &path, const QString &title) {
#ifdef Q_OS_WIN
	const auto local = QDir::fromNativeSeparators(path);
	if (local.startsWith("//") || !QDir::isAbsolutePath(local)
		|| local.mid(2).contains(':') || local.contains(QChar(0))) {
		controller->showToast(QString::fromUtf8("Для просмотра нужен локальный PDF-файл."));
		return;
	}
	const auto info = QFileInfo(local);
	if (!info.isFile() || info.size() <= 0 || info.size() > 128 * 1024 * 1024) {
		controller->showToast(QString::fromUtf8("Не удалось открыть PDF. Максимальный размер — 128 МиБ."));
		return;
	}
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(title));
		box->setWidth(st::boxWideWidth * 3 / 2);
		box->setMaxHeight(st::boxWideWidth * 2);
		box->addTopButton(st::boxTitleClose, [=] { box->closeBox(); });
		struct State {
			int page = 0;
			int count = 0;
			bool busy = false;
			QImage image;
			QPointer<Ui::RoundButton> previous;
			QPointer<Ui::RoundButton> next;
		};
		const auto state = box->lifetime().make_state<State>();
		const auto closed = std::make_shared<std::atomic<bool>>(false);
		box->lifetime().add([closed] { closed->store(true); });
		const auto content = box->verticalLayout();
		const auto status = content->add(object_ptr<Ui::FlatLabel>(content,
			rpl::single(QString::fromUtf8("Открываем PDF…")), st::boxLabel), st::boxRowPadding);
		const auto canvas = content->add(object_ptr<Ui::RpWidget>(content), st::boxRowPadding);
		const auto pageWidth = st::boxWideWidth * 3 / 2
			- st::boxRowPadding.left() - st::boxRowPadding.right();
		canvas->resize(pageWidth, pageWidth);
		canvas->paintRequest() | rpl::on_next([=] {
			auto painter = QPainter(canvas);
			painter.fillRect(canvas->rect(), st::boxDividerBg);
			if (!state->image.isNull()) {
				const auto quality = PainterHighQualityEnabler(painter);
				auto target = QRect(QPoint(), state->image.size().scaled(canvas->size(), Qt::KeepAspectRatio));
				target.moveCenter(canvas->rect().center());
				painter.drawImage(target, state->image);
			}
		}, canvas->lifetime());
		const auto request = [=](int index) {
			if (state->busy || index < 0 || (state->count && index >= state->count)) return;
			state->busy = true;
			state->image = {};
			canvas->update();
			state->previous->setDisabled(true);
			state->next->setDisabled(true);
			status->setText(QString::fromUtf8("Загружаем страницу %1…").arg(index + 1));
			RenderPage(local, index, closed, crl::guard(box.get(), [=](PageResult result) {
				state->busy = false;
				state->count = result.count;
				state->page = index;
				state->image = std::move(result.image);
				status->setText(state->image.isNull()
					? QString::fromUtf8("Не удалось открыть страницу. Документ может быть повреждён или защищён паролем.")
					: QString::fromUtf8("Страница %1 из %2").arg(index + 1).arg(state->count));
				if (!state->image.isNull()) canvas->resize(pageWidth,
					std::clamp(pageWidth * state->image.height() / state->image.width(), 1, pageWidth * 2));
				canvas->update();
				state->previous->setDisabled(index <= 0);
				state->next->setDisabled(index + 1 >= state->count);
			}));
		};
		state->previous = box->addButton(rpl::single(QString::fromUtf8("←")), [=] { request(state->page - 1); });
		state->next = box->addButton(rpl::single(QString::fromUtf8("→")), [=] { request(state->page + 1); });
		box->addButton(rpl::single(QString::fromUtf8("Повторить")), [=] { request(state->page); });
		box->addButton(rpl::single(QString::fromUtf8("Открыть внешне")), [=] { File::Launch(local); });
		request(0);
	}));
#else
	File::Launch(path);
#endif
}

}
