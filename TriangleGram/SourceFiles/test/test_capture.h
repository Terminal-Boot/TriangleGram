#pragma once

#include <QtCore/QPointer>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>

namespace Test {

[[nodiscard]] QImage GrabWidget(not_null<QWidget*> widget);

[[nodiscard]] QImage GrabRect(
	not_null<QWidget*> widget,
	const QRect &logicalRect);

[[nodiscard]] QString RectText(const QRect &rect);

[[nodiscard]] QString MisframedDetails(
	not_null<QWidget*> widget,
	const QRect &logicalRect);

[[nodiscard]] QString WidgetDescription(not_null<QWidget*> widget);

[[nodiscard]] bool LooksBlank(const QImage &image);

class MappedRect;

class PreparedWidgetCapture final {
public:
	[[nodiscard]] bool prepare(QWidget *widget);
	[[nodiscard]] bool prepare(
		QWidget *owner,
		QWidget *origin,
		const QRect &localRect);
	[[nodiscard]] bool prepare(
		QWidget *owner,
		const MappedRect &target);
	[[nodiscard]] bool prepareCrop(
		QWidget *owner,
		QWidget *descendant,
		const QRect &crop);
	void invalidate(QString reason);
	[[nodiscard]] bool save(const QString &name);

	[[nodiscard]] QWidget *widget() const;
	[[nodiscard]] const QImage &image() const;
	[[nodiscard]] QString pendingReason() const;

private:
	QPointer<QWidget> _widget;
	QImage _image;
	QRect _globalGeometry;
	QString _pendingReason;
};

QString SaveImage(const QImage &image, const QString &name);

bool CaptureWidget(not_null<QWidget*> widget, const QString &name);
bool CaptureRect(
	not_null<QWidget*> widget,
	const QRect &logicalRect,
	const QString &name);

bool CaptureMappedRect(
	not_null<QWidget*> widget,
	not_null<QWidget*> rectOrigin,
	const QRect &logicalRect,
	const QString &name);

class MappedRect final {
public:
	[[nodiscard]] static MappedRect Local(
		not_null<QWidget*> widget,
		const QRect &rect);
	[[nodiscard]] static MappedRect InParent(
		not_null<QWidget*> widget,
		const QRect &rect);

	[[nodiscard]] QWidget *widget() const;
	[[nodiscard]] QWidget *origin() const;
	[[nodiscard]] QRect rect() const;
	[[nodiscard]] bool parentRelative() const;

private:
	MappedRect(
		not_null<QWidget*> widget,
		const QRect &rect,
		bool parentRelative);

	QPointer<QWidget> _widget;
	QRect _rect;
	bool _parentRelative = false;

};

struct MappedTarget {
	QPointer<QWidget> origin;
	QPointer<QWidget> owner;
	QPointer<QWidget> viewport;
	QRect local;
	QRect mapped;
	QRect inViewport;
	QString identity;
	QString refusal;
	QString binding;

	[[nodiscard]] bool resolved() const {
		return origin && owner && refusal.isEmpty();
	}
};

[[nodiscard]] MappedTarget ReadMappedTarget(
	QWidget *owner,
	QWidget *origin,
	const QRect &localRect);
[[nodiscard]] bool MappedTargetReady(
	QWidget *owner,
	QWidget *origin,
	const QRect &localRect);
[[nodiscard]] QString MappedTargetDetails(const MappedTarget &reading);
bool CaptureMappedTarget(
	QWidget *owner,
	QWidget *origin,
	const QRect &localRect,
	const QString &name);
[[nodiscard]] MappedTarget ReadMappedTarget(
	QWidget *owner,
	const MappedRect &target);
bool CaptureMappedTarget(
	QWidget *owner,
	const MappedRect &target,
	const QString &name);

struct PaintingLayerRootResult {
	QPointer<QWidget> widget;
	QString refusal;

	[[nodiscard]] bool resolved() const {
		return widget != nullptr;
	}
};

[[nodiscard]] PaintingLayerRootResult PaintingLayerRoot(QWidget *box);

bool CaptureInLayerRoot(not_null<QWidget*> box, const QString &name);

bool CaptureBoxLayer(not_null<QWidget*> box, const QString &name);

struct WindowMappedCapture {
	QPointer<QWidget> window;
	QRect mapped;
	QString refusal;
	QString identity;

	[[nodiscard]] bool resolved() const {
		return window != nullptr;
	}
};

[[nodiscard]] WindowMappedCapture ReadViaWindow(QWidget *widget);
[[nodiscard]] QImage GrabViaWindow(QWidget *widget);
[[nodiscard]] bool ViaWindowReady(QWidget *widget);
[[nodiscard]] QString ViaWindowDetails(QWidget *widget);
bool CaptureViaWindow(not_null<QWidget*> widget, const QString &name);

struct StrictRender {
	QPointer<QWidget> owner;
	QString identity;
	QRect rendered;
	QRect crop;
	QRect pixels;
	QImage image;
	QString refusal;

	[[nodiscard]] bool valid() const;
};

[[nodiscard]] StrictRender RenderStrict(
	QWidget *owner,
	const QRect &rendered,
	const QRect &crop);

[[nodiscard]] QString StrictRenderText(const StrictRender &render);

struct StrictComparison {
	int compared = 0;
	int differing = -1;
	int maxChannelDelta = -1;
	QPoint first = QPoint(-1, -1);
	QString refusal;

	[[nodiscard]] bool equal() const;
};

[[nodiscard]] StrictComparison CompareStrict(
	const StrictRender &a,
	const StrictRender &b);

[[nodiscard]] QString StrictComparisonText(
	const StrictComparison &comparison);

[[nodiscard]] QImage Crop(const QImage &image, const QRect &pixelRect);

[[nodiscard]] QRect DevicePixelRect(const QRect &logical, qreal ratio);

[[nodiscard]] QImage Zoom(const QImage &image, int factor);

[[nodiscard]] QImage ContactSheet(const std::vector<QImage> &images);

}
