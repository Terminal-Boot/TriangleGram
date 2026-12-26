#pragma once

#include <QtCore/QObject>

#if defined QT_QUICKWIDGETS_LIB && defined QT_WAYLANDCOMPOSITOR_LIB
#include <QtWaylandCompositor/qtwaylandcompositor-config.h>

#if QT_CONFIG(wayland_compositor_quick)
#include <QtWaylandCompositor/QWaylandQuickCompositor>

#define DESKTOP_APP_WEBVIEW_WAYLAND_COMPOSITOR

class QQuickWidget;

namespace Webview {

class Compositor : public QWaylandQuickCompositor {
public:
	Compositor(const QByteArray &socketName = {});
	~Compositor();

	void setWidget(QQuickWidget *widget);

private:
	class Output;
	class Chrome;

	struct Private;
	const std::unique_ptr<Private> _private;
};

}
#endif
#endif

#ifndef DESKTOP_APP_WEBVIEW_WAYLAND_COMPOSITOR
namespace Webview {

class Compositor : public QObject {
public:
	Compositor(const QByteArray &socketName = {}) {}
	QString socketName() { return {}; }
};

}
#endif
