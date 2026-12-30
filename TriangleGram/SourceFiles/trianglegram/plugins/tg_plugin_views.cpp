#include "trianglegram/plugins/tg_plugin_views.h"

#include "core/application.h"
#include "trianglegram/plugins/tg_plugins.h"
#include "trianglegram/ui/bitmap_cache.h"
#include "ui/layers/generic_box.h"
#include "ui/rp_widget.h"
#include "ui/widgets/scroll_area.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "window/themes/window_theme.h"
#include "mainwindow.h"
#include "ui/ui_utility.h"
#include "styles/palette.h"
#include "styles/style_layers.h"
#include "styles/style_window.h"

#include <QtWidgets/QScrollBar>

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QThread>
#include <QtCore/QTimer>
#include <QtGui/QCursor>
#include <QtGui/QFontMetrics>
#include <QtGui/QGuiApplication>
#include <QtGui/QLinearGradient>
#include <QtGui/QPaintEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>
#include <QtGui/QScreen>
#include <QtGui/QTextCursor>
#include <QtGui/QTextDocument>
#include <QtWidgets/QTextEdit>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QSlider>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QVBoxLayout>

#include <QGraphicsOpacityEffect>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>

namespace TgPlugins::Views {
namespace {

[[nodiscard]] QPoint Translation(QWidget *widget) {
	return QPoint(
		int(widget->property("tgPlgTx").toDouble()),
		int(widget->property("tgPlgTy").toDouble()));
}

class FrameBoxLayout final : public QVBoxLayout {
public:
	using QVBoxLayout::QVBoxLayout;

	QSize sizeHint() const override {
		return accumulate(false);
	}
	QSize minimumSize() const override {
		return accumulate(true);
	}
	void setGeometry(const QRect &rect) override {
		QLayout::setGeometry(rect);
		const auto area = contentsRect();
		for (auto i = 0; i != count(); ++i) {
			const auto item = itemAt(i);
			if (!item || item->isEmpty()) {
				continue;
			}
			const auto align = item->alignment();
			const auto hint = item->sizeHint();
			const auto min = item->minimumSize();
			const auto max = item->maximumSize();
			const auto dirs = item->expandingDirections();
			auto w = ((dirs & Qt::Horizontal)
				&& !(align & Qt::AlignHorizontal_Mask))
				? area.width()
				: std::min(area.width(), hint.width());
			auto h = ((dirs & Qt::Vertical)
				&& !(align & Qt::AlignVertical_Mask))
				? area.height()
				: std::min(area.height(), hint.height());
			w = std::clamp(w, min.width(), std::max(min.width(), max.width()));
			h = std::clamp(h, min.height(), std::max(min.height(), max.height()));
			auto x = area.x();
			if (align & Qt::AlignRight) {
				x = area.x() + area.width() - w;
			} else if (align & Qt::AlignHCenter) {
				x = area.x() + (area.width() - w) / 2;
			}
			auto y = area.y();
			if (align & Qt::AlignBottom) {
				y = area.y() + area.height() - h;
			} else if (align & Qt::AlignVCenter) {
				y = area.y() + (area.height() - h) / 2;
			}
			auto target = QRect(x, y, w, h);
			if (const auto widget = item->widget()) {
				target.translate(Translation(widget));
			}
			item->setGeometry(target);
		}
	}

private:
	[[nodiscard]] QSize accumulate(bool minimum) const {
		auto result = QSize();
		for (auto i = 0; i != count(); ++i) {
			const auto item = itemAt(i);
			if (!item || item->isEmpty()) {
				continue;
			}
			result = result.expandedTo(minimum
				? item->minimumSize()
				: item->sizeHint());
		}
		const auto margins = contentsMargins();
		return result + QSize(
			margins.left() + margins.right(),
			margins.top() + margins.bottom());
	}

};

void SetTranslation(
		QWidget *widget,
		std::optional<double> tx,
		std::optional<double> ty,
		int duration,
		QAnimationGroup *group) {
	const auto old = Translation(widget);
	if (tx) {
		widget->setProperty("tgPlgTx", *tx);
	}
	if (ty) {
		widget->setProperty("tgPlgTy", *ty);
	}
	const auto target = widget->pos() - old + Translation(widget);
	if (!group || duration <= 0) {
		widget->move(target);
		return;
	}
	auto shift = new QPropertyAnimation(widget, "pos", group);
	shift->setDuration(duration);
	shift->setStartValue(widget->pos());
	shift->setEndValue(target);
	shift->setEasingCurve(QEasingCurve(QEasingCurve::OutQuad));
	group->addAnimation(shift);
}

class SheetHolder : public Ui::RpWidget {
public:
	using Ui::RpWidget::RpWidget;

	void setContent(not_null<QWidget*> widget) {
		content = widget;
		widget->setParent(this);
		widget->show();
	}

	void remeasure() {
		resizeToWidth(widthNoMargins());
	}

	[[nodiscard]] int naturalWidth(int maxWidth = 0) const {
		if (!content) {
			return 0;
		}
		const auto hint = content->sizeHint().width();
		if (maxWidth <= 0 || !content->hasHeightForWidth()) {
			return hint;
		}
		const auto target = content->heightForWidth(maxWidth);
		auto low = std::clamp(hint, 1, maxWidth);
		if (content->heightForWidth(low) <= target) {
			return low;
		}
		auto high = maxWidth;
		while (low + 1 < high) {
			const auto middle = (low + high) / 2;
			if (content->heightForWidth(middle) <= target) {
				high = middle;
			} else {
				low = middle;
			}
		}
		return high;
	}

protected:
	int resizeGetHeight(int newWidth) override {
		if (!content) {
			return heightNoMargins();
		}
		const auto height = content->hasHeightForWidth()
			? int(content->heightForWidth(newWidth))
			: content->sizeHint().height();
		content->resize(newWidth, std::max(height, 0));
		LOG(("PluginViews: sheet size %1x%2").arg(newWidth).arg(content->height()));
		return content->height();
	}

private:
	QPointer<QWidget> content;

};

struct SheetEntry {
	QPointer<QWidget> root;
	QPointer<SheetHolder> holder;
	Fn<void()> close;
};

std::map<int64, SheetEntry> Sheets;

struct OverlayEntry {
	QPointer<Ui::RpWidget> frame;
	QPointer<SheetHolder> holder;
	int x = 0;
	int y = 0;
	int width = -2;
	int height = -2;
	int gravity = 0;
};

std::map<int64, OverlayEntry> Overlays;
std::map<int64, QPointer<QWidget>> Widgets;
TriangleGram::BitmapCache Canvases;
QMutex MetricsMutex;
double DpScale = 0.;
int WidthPx = 0;
int HeightPx = 0;
std::atomic<int> OverlayWidth = 0;
std::atomic<int> OverlayHeight = 0;
std::atomic<bool> OverlayDark = true;
std::atomic<int64> NextNativeBitmapId = -1000000;
QMutex MediaGlowMutex;
QImage MediaGlowCachedImage;
QPointer<QObject> MediaGlowRepaintGuard;
Fn<void()> MediaGlowRepaintFn;

void PaintOps(QPainter &p, const QJsonArray &ops);

struct RippleWave {
	QPointF origin;
	qint64 startedMs = 0;
	double intensity = 1.;
	double durationMs = 560.;
};

class DrawOverlayWidget final : public Ui::RpWidget {
public:
	explicit DrawOverlayWidget(QWidget *parent)
	: RpWidget(parent) {
		setAttribute(Qt::WA_TransparentForMouseEvents, true);
		setAttribute(Qt::WA_NoSystemBackground, true);
		setAttribute(Qt::WA_TranslucentBackground, true);
		setFocusPolicy(Qt::NoFocus);
		if (parent) {
			parent->installEventFilter(this);
			setGeometry(parent->rect());
		}
		_rippleTimer = new QTimer(this);
		_rippleTimer->setTimerType(Qt::PreciseTimer);
		_rippleTimer->setInterval(16);
		QObject::connect(_rippleTimer, &QTimer::timeout, this, [this] {
			const auto now = crl::now();
			_ripples.erase(std::remove_if(_ripples.begin(), _ripples.end(), [=](const RippleWave &wave) {
				return now - wave.startedMs >= wave.durationMs;
			}), _ripples.end());
			if (_ripples.empty()) {
				_rippleTimer->stop();
			}
			updateRipples(now);
		});
		show();
		raise();
	}

	void setFrame(QJsonArray ops) {
		syncBounds();
		if (_ops == ops && std::none_of(
				ops.constBegin(),
				ops.constEnd(),
				[](const QJsonValue &value) {
					return value.toObject().value(u"op"_q).toString() == u"bitmap"_q;
				})) {
			return;
		}
		_ops = std::move(ops);
		update();
	}

	void clearOps() {
		if (!_ops.isEmpty()) {
			_ops = QJsonArray();
			update();
		}
	}

	[[nodiscard]] bool hasRipples() const {
		return !_ripples.empty();
	}

	void addRipple(double x, double y, double intensity) {
		syncBounds();
		const auto w = std::max(1, width());
		const auto h = std::max(1, height());
		QPointF origin(x, y);
		if (x <= 0. && y <= 0.) {
			const auto cursor = mapFromGlobal(QCursor::pos());
			if (rect().contains(cursor)) {
				origin = QPointF(cursor);
			} else {
				origin = QPointF(w * 0.5, h * 0.86);
			}
		} else {
			origin = QPointF(
				std::clamp(x, 0., double(w)),
				std::clamp(y, 0., double(h)));
		}
		const auto clamped = std::clamp(intensity, 0.2, 2.5);
		if (_ripples.size() >= 6) {
			_ripples.erase(_ripples.begin());
		}
		_ripples.push_back(RippleWave{
			.origin = origin,
			.startedMs = crl::now(),
			.intensity = clamped,
			.durationMs = 520. + 90. * std::min(clamped, 1.8),
		});
		if (!_rippleTimer->isActive()) {
			_rippleTimer->start();
		}
		raise();
		updateRipples(_ripples.back().startedMs);
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override {
		if (watched == parentWidget()) {
			if (event->type() == QEvent::Resize) {
				if (const auto p = parentWidget()) {
					setGeometry(p->rect());
					OverlayWidth.store(p->width());
					OverlayHeight.store(p->height());
					if (!_ripples.empty()) {
						updateRipples(crl::now());
					}
				}
			} else if (event->type() == QEvent::ChildAdded) {
				crl::on_main(this, [this] {
					raise();
				});
			}
		}
		return RpWidget::eventFilter(watched, event);
	}

	void paintEvent(QPaintEvent *e) override {
		if (_ops.isEmpty() && !_rippleArea.intersects(e->rect())) {
			return;
		}
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		if (!_ops.isEmpty()) {
			PaintOps(p, _ops);
		}
		_rippleTransformed = !p.worldTransform().isIdentity();
		p.setPen(Qt::NoPen);
		for (const auto &ring : _rippleRings) {
			p.setBrush(ring);
			p.drawEllipse(ring.center(), ring.radius(), ring.radius());
		}
	}

private:
	void syncBounds() {
		if (const auto p = parentWidget()) {
			if (geometry() != p->rect()) {
				setGeometry(p->rect());
			}
			OverlayWidth.store(p->width());
			OverlayHeight.store(p->height());
		}
		OverlayDark.store(Window::Theme::IsNightMode());
	}

	void addRing(const QRadialGradient &ring, double innerStop) {
		const auto outer = ring.radius();
		const auto square = [&](double r) {
			return QRectF(
				ring.center() - QPointF(r, r),
				QSizeF(2. * r, 2. * r)).toAlignedRect();
		};
		auto area = QRegion(square(outer + 2.).intersected(rect()));
		const auto halfSide = 0.70 * innerStop * outer - 2.;
		if (halfSide > 0.) {
			area -= square(halfSide);
		}
		_rippleArea += area;
		_rippleRings.push_back(ring);
	}

	void updateRipples(qint64 now) {
		const auto previous = _rippleArea;
		_rippleArea = QRegion();
		_rippleRings.clear();
		const auto diag = std::hypot(double(width()), double(height()));
		const auto dark = Window::Theme::IsNightMode();
		const auto baseAccent = st::windowBgActive->c;
		for (auto it = _ripples.begin(); it != _ripples.end(); ++it) {
			const auto elapsed = double(now - it->startedMs);
			const auto t = elapsed / it->durationMs;
			if (t >= 1.) {
				continue;
			}
			const auto ct = std::clamp(t, 0., 1.);
			const auto ease = 1. - std::pow(1. - ct, 3.);
			const auto fade = std::pow(1. - ct, 1.65);
			const auto strength = std::clamp(it->intensity, 0.2, 2.5);
			const auto maxR = diag * (0.42 + 0.30 * std::min(strength, 1.8));
			const auto radius = 14. + maxR * ease;
			const auto band = std::max(14., (44. + 30. * strength) * (1. - 0.45 * ease));
			const auto outerR = radius + band * 0.55;
			const auto innerPos = std::clamp((radius - band * 0.65) / outerR, 0., 0.94);
			const auto peakPos = std::clamp(radius / outerR, innerPos + 0.01, 0.97);
			const auto rimPos = std::clamp((radius + band * 0.22) / outerR, peakPos + 0.005, 0.99);

			auto tint = dark
				? QColor(
					std::min(255, (baseAccent.red() + 255) / 2),
					std::min(255, (baseAccent.green() + 255) / 2),
					std::min(255, (baseAccent.blue() + 255) / 2))
				: baseAccent;
			auto rim = dark ? QColor(255, 255, 255) : baseAccent.lighter(125);
			const auto mainAlpha = int(std::clamp((dark ? 68. : 54.) * strength * fade, 0., 145.));
			const auto rimAlpha = int(std::clamp((dark ? 112. : 84.) * strength * fade, 0., 185.));

			if (mainAlpha == 0 && rimAlpha == 0) {
				continue;
			}
			QRadialGradient grad(it->origin, outerR);
			grad.setColorAt(0., Qt::transparent);
			grad.setColorAt(innerPos, Qt::transparent);
			tint.setAlpha(mainAlpha);
			grad.setColorAt(peakPos, tint);
			rim.setAlpha(rimAlpha);
			grad.setColorAt(rimPos, rim);
			grad.setColorAt(1., Qt::transparent);

			addRing(grad, innerPos);

			const auto echoAlpha = int(mainAlpha * 0.45);
			if (radius > 42. && echoAlpha > 0) {
				const auto echoR = radius * 0.72;
				const auto echoBand = band * 0.5;
				const auto echoOuter = echoR + echoBand * 0.5;
				const auto echoIn = std::clamp((echoR - echoBand * 0.5) / echoOuter, 0., 0.92);
				const auto echoPeak = std::clamp(echoR / echoOuter, echoIn + 0.01, 0.98);
				QRadialGradient echoGrad(it->origin, echoOuter);
				echoGrad.setColorAt(0., Qt::transparent);
				echoGrad.setColorAt(echoIn, Qt::transparent);
				tint.setAlpha(echoAlpha);
				echoGrad.setColorAt(echoPeak, tint);
				echoGrad.setColorAt(1., Qt::transparent);
				addRing(echoGrad, echoIn);
			}
		}
		if (isVisible()) {
			if (!_ops.isEmpty() && _rippleTransformed) {
				update();
			} else if (!previous.isEmpty() || !_rippleArea.isEmpty()) {
				update(previous + _rippleArea);
			}
		}
	}

	QJsonArray _ops;
	std::vector<RippleWave> _ripples;
	std::vector<QRadialGradient> _rippleRings;
	QRegion _rippleArea;
	bool _rippleTransformed = false;
	QTimer *_rippleTimer = nullptr;

};

struct MotionEntry {
	qint64 startedMs = 0;
	int delayMs = 0;
	int style = 0;
	double factor = 1.;
	bool out = false;
	QRect bounds;

	[[nodiscard]] double duration() const {
		switch (style) {
		case 1: return 420. * factor;
		case 2: return 320. * factor;
		case 3: return 340. * factor;
		default: return 260. * factor;
		}
	}
};

struct MotionOwnerState {
	uint64 historyKey = 0;
	qint64 cascadeUntilMs = 0;
	int cascadeCount = 0;
	base::flat_set<uint64> seen;
	base::flat_map<uint64, MotionEntry> active;
	QPointer<QTimer> timer;
};

std::map<const QWidget*, MotionOwnerState> MotionOwners;

[[nodiscard]] double EvalCubicBezierY(double x, double x1, double y1, double x2, double y2) {
	const auto cx = std::clamp(x, 0., 1.);
	auto t = cx;
	const auto sampleX = [&](double u) {
		const auto inv = 1. - u;
		return 3. * inv * inv * u * x1 + 3. * inv * u * u * x2 + u * u * u;
	};
	const auto sampleDx = [&](double u) {
		const auto inv = 1. - u;
		return 3. * inv * inv * x1 + 6. * inv * u * (x2 - x1) + 3. * u * u * (1. - x2);
	};
	for (auto i = 0; i < 6; ++i) {
		const auto dx = sampleDx(t);
		if (std::abs(dx) < 1e-6) {
			break;
		}
		t = std::clamp(t - (sampleX(t) - cx) / dx, 0., 1.);
	}
	const auto inv = 1. - t;
	return 3. * inv * inv * t * y1 + 3. * inv * t * t * y2 + t * t * t;
}

[[nodiscard]] double MotionEaseOut(double t) {
	const auto u = 1. - std::clamp(t, 0., 1.);
	return 1. - u * u * u;
}

[[nodiscard]] double MotionEaseOutQuint(double t) {
	const auto u = 1. - std::clamp(t, 0., 1.);
	return 1. - u * u * u * u * u;
}

[[nodiscard]] double MotionSpringPop(double t) {
	return EvalCubicBezierY(t, 0.22, 1.08, 0.36, 1.0);
}

void BoxBlurHorizontal(const QRgb *src, QRgb *dst, int w, int h, int radius) {
	const auto div = radius * 2 + 1;
	for (auto y = 0; y < h; ++y) {
		const auto row = src + y * w;
		const auto out = dst + y * w;
		int64 sumA = 0, sumR = 0, sumG = 0, sumB = 0;
		for (auto i = -radius; i <= radius; ++i) {
			const auto p = row[std::clamp(i, 0, w - 1)];
			sumA += qAlpha(p);
			sumR += qRed(p);
			sumG += qGreen(p);
			sumB += qBlue(p);
		}
		for (auto x = 0; x < w; ++x) {
			out[x] = qRgba(
				int(sumR / div),
				int(sumG / div),
				int(sumB / div),
				int(sumA / div));
			const auto addP = row[std::min(x + radius + 1, w - 1)];
			const auto subP = row[std::max(x - radius, 0)];
			sumA += qAlpha(addP) - qAlpha(subP);
			sumR += qRed(addP) - qRed(subP);
			sumG += qGreen(addP) - qGreen(subP);
			sumB += qBlue(addP) - qBlue(subP);
		}
	}
}

void BoxBlurVertical(const QRgb *src, QRgb *dst, int w, int h, int radius) {
	const auto div = radius * 2 + 1;
	for (auto x = 0; x < w; ++x) {
		int64 sumA = 0, sumR = 0, sumG = 0, sumB = 0;
		for (auto i = -radius; i <= radius; ++i) {
			const auto p = src[std::clamp(i, 0, h - 1) * w + x];
			sumA += qAlpha(p);
			sumR += qRed(p);
			sumG += qGreen(p);
			sumB += qBlue(p);
		}
		for (auto y = 0; y < h; ++y) {
			dst[y * w + x] = qRgba(
				int(sumR / div),
				int(sumG / div),
				int(sumB / div),
				int(sumA / div));
			const auto addP = src[std::min(y + radius + 1, h - 1) * w + x];
			const auto subP = src[std::max(y - radius, 0) * w + x];
			sumA += qAlpha(addP) - qAlpha(subP);
			sumR += qRed(addP) - qRed(subP);
			sumG += qGreen(addP) - qGreen(subP);
			sumB += qBlue(addP) - qBlue(subP);
		}
	}
}

QPointer<DrawOverlayWidget> ActiveDrawOverlay;
QPointer<QWidget> ActiveDrawOverlayHost;

[[nodiscard]] Window::SessionController *ActiveController() {
	if (const auto window = Core::App().activePrimaryWindow()) {
		return window->sessionController();
	}
	return nullptr;
}

class ClickLabel : public QLabel {
public:
	using QLabel::QLabel;

	Fn<void()> handler;

protected:
	void mouseReleaseEvent(QMouseEvent *event) override {
		if (rect().contains(event->pos()) && handler) {
			handler();
		}
		QLabel::mouseReleaseEvent(event);
	}

};

[[nodiscard]] QColor FromArgb(int64 value) {
	const auto argb = uint32(int32(value));
	return QColor(
		int((argb >> 16) & 0xFF),
		int((argb >> 8) & 0xFF),
		int(argb & 0xFF),
		int((argb >> 24) & 0xFF));
}

[[nodiscard]] int SheetWidth() {
	return std::clamp(
		WidthPx - int(st::boxPadding.left() + st::boxPadding.right()),
		360,
		840);
}

[[nodiscard]] Qt::Alignment AlignmentFromGravity(int gravity) {
	auto result = Qt::Alignment();
	if (gravity & 0x1) result |= Qt::AlignHCenter;
	if (gravity & 0x2) result |= Qt::AlignLeft;
	if (gravity & 0x4) result |= Qt::AlignRight;
	if (gravity & 0x10) result |= Qt::AlignVCenter;
	if (gravity & 0x20) result |= Qt::AlignTop;
	if (gravity & 0x40) result |= Qt::AlignBottom;
	if (gravity & 0x200) result |= Qt::AlignRight;
	if (!result) result = Qt::AlignLeft | Qt::AlignVCenter;
	return result;
}

void ApplySize(QWidget *widget, const QJsonObject &params) {
	const auto w = params.contains(u"w"_q) ? params.value(u"w"_q).toInt() : -2;
	const auto h = params.contains(u"h"_q) ? params.value(u"h"_q).toInt() : -2;
	if (w > 0) {
		widget->setFixedWidth(std::min(w, SheetWidth()));
	} else if (w == -1) {
		widget->setSizePolicy(QSizePolicy::Expanding, widget->sizePolicy().verticalPolicy());
	}
	if (h > 0) {
		widget->setFixedHeight(h);
	} else if (h == -1) {
		widget->setSizePolicy(widget->sizePolicy().horizontalPolicy(), QSizePolicy::Expanding);
	}
}

void ApplyBackground(QWidget *widget, const QJsonObject &data) {
	if (data.isEmpty()) {
		return;
	}
	const auto kind = data.value(u"kind"_q).toString();
	if (kind == u"bitmap"_q) {
		return;
	}
	auto parts = QStringList();
	if (data.contains(u"color"_q)) {
		parts << u"background-color: %1"_q
			.arg(FromArgb(qint64(data.value(u"color"_q).toDouble())).name(QColor::HexArgb));
	}
	if (data.contains(u"radius"_q) && data.value(u"radius"_q).toDouble() > 0.) {
		parts << u"border-radius: %1px"_q.arg(
			int(data.value(u"radius"_q).toDouble()));
	}
	const auto stroke = data.value(u"stroke"_q).toArray();
	if (stroke.size() == 2) {
		parts << u"border: %1px solid %2"_q
			.arg(int(stroke[0].toDouble()))
			.arg(FromArgb(qint64(stroke[1].toDouble())).name(QColor::HexArgb));
	}
	widget->setStyleSheet(parts.join(u"; "_q));
}

[[nodiscard]] QWidget *BuildNode(
	const QJsonObject &node,
	QWidget *parent);

void BuildChildren(
		const QJsonObject &node,
		not_null<QBoxLayout*> layout,
		not_null<QWidget*> parent,
		bool frame) {
	const auto children = node.value(u"children"_q).toArray();
	for (const auto &value : children) {
		const auto entry = value.toObject();
		const auto params = entry.value(u"params"_q).toObject();
		auto child = BuildNode(entry.value(u"view"_q).toObject(), parent);
		if (!child) {
			continue;
		}
		ApplySize(child, params);
		const auto gravity = params.value(u"gravity"_q);
		const auto margins = params.value(u"margins"_q).toArray();
		auto wrapped = child;
		if (margins.size() == 4
			&& (margins[0].toInt() || margins[1].toInt()
				|| margins[2].toInt() || margins[3].toInt())) {
			auto holder = new QWidget(parent);
			holder->setAttribute(Qt::WA_TransparentForMouseEvents);
			auto inner = new QVBoxLayout(holder);
			inner->setContentsMargins(
				margins[0].toInt(), margins[1].toInt(),
				margins[2].toInt(), margins[3].toInt());
			inner->setSpacing(0);
			inner->addWidget(child);
			child->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
			ApplySize(holder, params);
			wrapped = holder;
		}
		if (wrapped != child) {
			wrapped->show();
		}
		auto stretch = 0;
		const auto weight = params.value(u"weight"_q).toDouble();
		if (!frame && weight > 0.) {
			stretch = std::max(1, int(std::round(weight * 100.)));
			const auto horizontal
				= (layout->direction() == QBoxLayout::LeftToRight)
				|| (layout->direction() == QBoxLayout::RightToLeft);
			const auto policy = wrapped->sizePolicy();
			if (horizontal && params.value(u"w"_q).toInt(-2) == 0) {
				wrapped->setSizePolicy(
					QSizePolicy::Ignored,
					policy.verticalPolicy());
			} else if (!horizontal && params.value(u"h"_q).toInt(-2) == 0) {
				wrapped->setSizePolicy(
					policy.horizontalPolicy(),
					QSizePolicy::Ignored);
			}
		}
		if (frame && gravity.isDouble()) {
			layout->addWidget(wrapped, 0, AlignmentFromGravity(gravity.toInt()));
		} else if (!frame && node.contains(u"child_gravity"_q)) {
			layout->addWidget(wrapped, stretch, AlignmentFromGravity(
				node.value(u"child_gravity"_q).toInt()));
		} else {
			layout->addWidget(wrapped, stretch);
		}
	}
}

[[nodiscard]] QBoxLayout *MakeLayout(const QJsonObject &node) {
	const auto type = node.value(u"type"_q).toString();
	const auto vertical = (type != u"linearlayout"_q)
		|| (node.value(u"orientation"_q).toInt(0) == 1);
	auto layout = (type == u"framelayout"_q)
		? static_cast<QBoxLayout*>(new FrameBoxLayout())
		: vertical
		? static_cast<QBoxLayout*>(new QVBoxLayout())
		: static_cast<QBoxLayout*>(new QHBoxLayout());
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);
	return layout;
}

void ApplyCommon(QWidget *widget, const QJsonObject &node) {
	Widgets[int64(node.value(u"id"_q).toDouble())] = widget;
	const auto padding = node.value(u"padding"_q).toArray();
	if (padding.size() == 4 && widget->layout()) {
		widget->layout()->setContentsMargins(
			padding[0].toInt(), padding[1].toInt(),
			padding[2].toInt(), padding[3].toInt());
	}
	ApplyBackground(widget, node.value(u"bg"_q).toObject());
	const auto visibility = node.value(u"visibility"_q).toInt(0);
	if (widget->parentWidget()) {
		widget->setVisible(visibility == 0);
	} else if (visibility != 0) {
		widget->hide();
	}
}

[[nodiscard]] QPixmap CanvasPixmap(int64 id) {
	return QPixmap::fromImage(Canvases.get(id));
}

[[nodiscard]] QWidget *BuildNode(
		const QJsonObject &node,
		QWidget *parent) {
	const auto id = int64(node.value(u"id"_q).toDouble());
	const auto type = node.value(u"type"_q).toString();
	LOG(("PluginViews: build type=%1 id=%2 children=%3").arg(
		type).arg(id).arg(node.value(u"children"_q).toArray().size()));
	if (type == u"scrollview"_q) {
		auto area = new Ui::ScrollArea(parent);
		const auto inner = BuildNode(
			node.value(u"children"_q).toArray().at(0)
				.toObject().value(u"view"_q).toObject(),
			nullptr);
		if (inner) {
			area->setWidget(inner);
			area->setWidgetResizable(true);
		}
		area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		ApplyCommon(area, node);
		Widgets[id] = area;
		return area;
	}
	if (type == u"textview"_q || type == u"edittext"_q) {
		if (type == u"edittext"_q) {
			auto edit = new QLineEdit(parent);
			edit->setText(node.value(u"text"_q).toString());
			edit->setPlaceholderText(node.value(u"hint"_q).toString());
		QObject::connect(edit, &QLineEdit::textChanged, [=](const QString &text) {
			TgPlugins::Plugins::Call(u"text_changed"_q, QJsonObject{
				{ u"id"_q, double(id) },
				{ u"text"_q, text },
			});
		});
			ApplySize(edit, QJsonObject());
			ApplyBackground(edit, node.value(u"bg"_q).toObject());
			Widgets[id] = edit;
			return edit;
		}
		auto label = new ClickLabel(parent);
		label->setTextFormat(Qt::PlainText);
		label->setText(node.value(u"text"_q).toString());
		const auto single = node.value(u"single_line"_q).toBool(false);
		label->setWordWrap(!single);
		auto font = label->font();
		const auto size = node.value(u"size"_q);
		if (size.isDouble()) {
			font.setPixelSize(size.toInt());
		}
		font.setBold(node.value(u"bold"_q).toBool(false));
		label->setFont(font);
		const auto color = node.value(u"color"_q);
		if (color.isDouble()) {
			label->setStyleSheet(u"color: %1"_q
				.arg(FromArgb(qint64(color.toDouble())).name(QColor::HexArgb)));
		}
		const auto gravity = node.value(u"gravity"_q);
		if (gravity.isDouble()) {
			label->setAlignment(AlignmentFromGravity(gravity.toInt()));
		}
		label->handler = [=] {
			TgPlugins::Plugins::Call(u"view_click"_q, QJsonObject{
				{ u"id"_q, double(id) },
			});
		};
		ApplySize(label, QJsonObject());
		Widgets[id] = label;
		return label;
	}
	if (type == u"button"_q) {
		auto button = new QPushButton(node.value(u"text"_q).toString(), parent);
		button->setCursor(Qt::PointingHandCursor);
		const auto color = node.value(u"color"_q);
		auto style = u"QPushButton { padding: 8px 16px; border: none; border-radius: 8px;"
			" background-color: %1; color: %2; }"_q.arg(
				st::activeButtonBg->c.name(QColor::HexArgb),
				color.isDouble()
					? FromArgb(qint64(color.toDouble())).name(QColor::HexArgb)
					: st::activeButtonFg->c.name(QColor::HexArgb));
		button->setStyleSheet(style);
		QObject::connect(button, &QPushButton::clicked, [=] {
			TgPlugins::Plugins::Call(u"view_click"_q, QJsonObject{
				{ u"id"_q, double(id) },
			});
		});
		ApplySize(button, QJsonObject());
		ApplyBackground(button, node.value(u"bg"_q).toObject());
		Widgets[id] = button;
		return button;
	}
	if (type == u"checkbox"_q || type == u"switch"_q) {
		auto box = new QCheckBox(node.value(u"text"_q).toString(), parent);
		box->setChecked(node.value(u"checked"_q).toBool());
		box->setCursor(Qt::PointingHandCursor);
		const auto color = node.value(u"color"_q);
		if (color.isDouble()) {
			box->setStyleSheet(u"color: %1"_q.arg(
				FromArgb(qint64(color.toDouble())).name(QColor::HexArgb)));
		}
		QObject::connect(box, &QCheckBox::toggled, [=](bool checked) {
			TgPlugins::Plugins::Call(u"view_checked"_q, QJsonObject{
				{ u"id"_q, double(id) },
				{ u"checked"_q, checked },
			});
		});
		ApplySize(box, QJsonObject());
		Widgets[id] = box;
		return box;
	}
	if (type == u"seekbar"_q) {
		auto slider = new QSlider(Qt::Horizontal, parent);
		slider->setRange(
			node.value(u"min"_q).toInt(0),
			node.value(u"max"_q).toInt(100));
		slider->setValue(node.value(u"progress"_q).toInt(0));
		QObject::connect(slider, &QSlider::valueChanged, [=](int value) {
			TgPlugins::Plugins::Call(u"view_progress"_q, QJsonObject{
				{ u"id"_q, double(id) },
				{ u"progress"_q, value },
			});
		});
		QObject::connect(slider, &QSlider::sliderPressed, [=] {
			TgPlugins::Plugins::Call(u"view_progress"_q, QJsonObject{
				{ u"id"_q, double(id) },
				{ u"progress"_q, slider->value() },
				{ u"phase"_q, u"start"_q },
			});
		});
		QObject::connect(slider, &QSlider::sliderReleased, [=] {
			TgPlugins::Plugins::Call(u"view_progress"_q, QJsonObject{
				{ u"id"_q, double(id) },
				{ u"progress"_q, slider->value() },
				{ u"phase"_q, u"stop"_q },
			});
		});
		ApplySize(slider, QJsonObject());
		Widgets[id] = slider;
		return slider;
	}
	if (type == u"progressbar"_q) {
		auto bar = new QProgressBar(parent);
		bar->setTextVisible(false);
		bar->setFixedHeight(4);
		if (node.value(u"indeterminate"_q).toBool()) {
			bar->setRange(0, 0);
		} else {
			bar->setRange(node.value(u"min"_q).toInt(0), node.value(u"max"_q).toInt(100));
			bar->setValue(node.value(u"progress"_q).toInt(0));
		}
		bar->setStyleSheet(u"QProgressBar { border: none; border-radius: 2px; background: %1; }"
			" QProgressBar::chunk { border-radius: 2px; background: %2; }"_q.arg(
				st::windowBgOver->c.name(QColor::HexArgb),
				st::windowActiveTextFg->c.name(QColor::HexArgb)));
		ApplySize(bar, QJsonObject());
		Widgets[id] = bar;
		return bar;
	}
	if (type == u"imageview"_q) {
		auto label = new QLabel(parent);
		const auto bitmap = node.value(u"bitmap"_q);
		if (bitmap.isDouble()) {
			label->setPixmap(CanvasPixmap(int64(bitmap.toDouble())));
		}
		ApplySize(label, QJsonObject());
		Widgets[id] = label;
		return label;
	}
	auto widget = new QWidget(parent);
	widget->setAttribute(Qt::WA_TransparentForMouseEvents, false);
	auto layout = MakeLayout(node);
	const auto frame = type == u"framelayout"_q;
	widget->setProperty("tgPlgFrame", frame);
	widget->setProperty(
		"tgPlgVertical",
		(type != u"linearlayout"_q)
			|| (node.value(u"orientation"_q).toInt(0) == 1));
	BuildChildren(node, layout, widget, frame);
	widget->setLayout(layout);
	ApplyCommon(widget, node);
	Widgets[id] = widget;
	return widget;
}

void RebuildChildren(QWidget *widget, const QJsonObject &payload) {
	const auto children = payload.value(u"children"_q).toArray();
	for (const auto &value : children) {
		const auto view = value.toObject().value(u"view"_q).toObject();
		const auto id = int64(view.value(u"id"_q).toDouble());
		const auto it = Widgets.find(id);
		if (it != Widgets.end() && it->second) {
			it->second->deleteLater();
			Widgets.erase(it);
		}
	}
	const auto padding = widget->layout()
		? widget->layout()->contentsMargins()
		: QMargins();
	delete widget->layout();
	const auto leftovers = widget->findChildren<QWidget*>(
		QString(),
		Qt::FindDirectChildrenOnly);
	for (auto child : leftovers) {
		child->deleteLater();
	}
	const auto frame = widget->property("tgPlgFrame").toBool();
	const auto vertical = !widget->property("tgPlgVertical").isValid()
		|| widget->property("tgPlgVertical").toBool();
	auto layout = frame
		? static_cast<QBoxLayout*>(new FrameBoxLayout())
		: vertical
		? static_cast<QBoxLayout*>(new QVBoxLayout())
		: static_cast<QBoxLayout*>(new QHBoxLayout());
	layout->setContentsMargins(padding);
	layout->setSpacing(0);
	BuildChildren(payload, layout, widget, frame);
	widget->setLayout(layout);
}

void RunAnimation(QWidget *widget, const QJsonObject &op) {
	auto group = new QParallelAnimationGroup(widget);
	auto effect = widget->graphicsEffect();
	if (op.contains(u"alpha"_q)) {
		if (!effect || !qobject_cast<QGraphicsOpacityEffect*>(effect)) {
			effect = new QGraphicsOpacityEffect(widget);
			widget->setGraphicsEffect(effect);
		}
		auto fade = new QPropertyAnimation(effect, "opacity", group);
		fade->setDuration(int(op.value(u"duration"_q).toInt()));
		fade->setStartValue(qobject_cast<QGraphicsOpacityEffect*>(effect)->opacity());
		fade->setEndValue(op.value(u"alpha"_q).toDouble());
		fade->setEasingCurve(QEasingCurve(QEasingCurve::OutQuad));
		group->addAnimation(fade);
	}
	const auto tx = op.value(u"tx"_q);
	const auto ty = op.value(u"ty"_q);
	if (tx.isDouble() || ty.isDouble()) {
		SetTranslation(
			widget,
			tx.isDouble() ? std::make_optional(tx.toDouble()) : std::nullopt,
			ty.isDouble() ? std::make_optional(ty.toDouble()) : std::nullopt,
			int(op.value(u"duration"_q).toInt()),
			group);
	}
	group->start(QAbstractAnimation::DeleteWhenStopped);
}

void ApplyUpdate(const QJsonObject &payload) {
	const auto id = int64(payload.value(u"id"_q).toDouble());
	LOG(("PluginViews: op=%1 id=%2").arg(
		payload.value(u"op"_q).toString()).arg(id));
	const auto op = payload.value(u"op"_q).toString();
	if (op == u"add_view"_q) {
		const auto parentIt = Widgets.find(
			int64(payload.value(u"parent"_q).toDouble()));
		if (parentIt == Widgets.end() || !parentIt->second) {
			return;
		}
		const auto parentWidget = parentIt->second;
		if (auto layout = qobject_cast<QBoxLayout*>(parentWidget->layout())) {
			auto child = BuildNode(payload.value(u"view"_q).toObject(), parentWidget);
			if (child) {
				const auto index = payload.value(u"index"_q).toInt(layout->count());
				layout->insertWidget(std::clamp(index, 0, layout->count()), child);
			}
		}
		return;
	}
	auto it = Widgets.find(id);
	if (it == Widgets.end() || !it->second) {
		return;
	}
	auto widget = it->second;
	if (op == u"checked"_q) {
		if (const auto box = qobject_cast<QCheckBox*>(widget.data())) {
			const auto blocker = QSignalBlocker(box);
			box->setChecked(payload.value(u"value"_q).toBool());
		}
		return;
	} else if (op == u"progress"_q || op == u"max"_q || op == u"min"_q
		|| op == u"indeterminate"_q) {
		const auto value = payload.value(u"value"_q).toInt();
		if (const auto slider = qobject_cast<QSlider*>(widget.data())) {
			const auto blocker = QSignalBlocker(slider);
			if (op == u"progress"_q) {
				slider->setValue(value);
			} else if (op == u"max"_q) {
				slider->setMaximum(value);
			} else if (op == u"min"_q) {
				slider->setMinimum(value);
			}
		} else if (const auto bar = qobject_cast<QProgressBar*>(widget.data())) {
			if (op == u"progress"_q) {
				bar->setValue(value);
			} else if (op == u"max"_q) {
				bar->setMaximum(value);
			} else if (op == u"min"_q) {
				bar->setMinimum(value);
			} else {
				bar->setRange(0, payload.value(u"value"_q).toBool() ? 0 : 100);
			}
		}
		return;
	}
	if (op == u"visibility"_q) {
		widget->setVisible(payload.value(u"value"_q).toInt() == 0);
	} else if (op == u"alpha"_q) {
		auto existing = qobject_cast<QGraphicsOpacityEffect*>(
			widget->graphicsEffect());
		if (!existing) {
			existing = new QGraphicsOpacityEffect(widget);
			widget->setGraphicsEffect(existing);
		}
		existing->setOpacity(payload.value(u"value"_q).toDouble());
	} else if (op == u"translation_x"_q) {
		SetTranslation(
			widget,
			payload.value(u"value"_q).toDouble(),
			std::nullopt,
			0,
			nullptr);
	} else if (op == u"translation_y"_q) {
		SetTranslation(
			widget,
			std::nullopt,
			payload.value(u"value"_q).toDouble(),
			0,
			nullptr);
	} else if (op == u"child_gravity"_q) {
		if (auto layout = widget->layout()) {
			const auto alignment = AlignmentFromGravity(
				payload.value(u"value"_q).toInt());
			for (auto i = 0; i != layout->count(); ++i) {
				layout->itemAt(i)->setAlignment(alignment);
			}
		}
	} else if (op == u"params"_q) {
		ApplySize(widget, payload);
		if (auto layout = widget->layout()) {
			const auto gravity = payload.value(u"gravity"_q);
			if (gravity.isDouble() && layout->count()) {
				layout->itemAt(0)->setAlignment(
					AlignmentFromGravity(gravity.toInt()));
			}
		}
	} else if (op == u"text"_q) {
		if (auto label = qobject_cast<QLabel*>(widget)) {
			label->setText(payload.value(u"value"_q).toString());
		} else if (auto edit = qobject_cast<QLineEdit*>(widget)) {
			edit->setText(payload.value(u"value"_q).toString());
		} else if (auto button = qobject_cast<QAbstractButton*>(widget)) {
			button->setText(payload.value(u"value"_q).toString());
		}
	} else if (op == u"color"_q) {
		widget->setStyleSheet(u"color: %1"_q
			.arg(FromArgb(qint64(payload.value(u"value"_q).toDouble()))
				.name(QColor::HexArgb)));
	} else if (op == u"size"_q) {
		auto font = widget->font();
		font.setPixelSize(payload.value(u"value"_q).toInt());
		widget->setFont(font);
	} else if (op == u"bold"_q) {
		auto font = widget->font();
		font.setBold(payload.value(u"value"_q).toBool());
		widget->setFont(font);
	} else if (op == u"gravity"_q) {
		if (auto label = qobject_cast<QLabel*>(widget)) {
			label->setAlignment(AlignmentFromGravity(payload.value(u"value"_q).toInt()));
		}
	} else if (op == u"single_line"_q) {
		if (auto label = qobject_cast<QLabel*>(widget)) {
			label->setWordWrap(!payload.value(u"value"_q).toBool());
		}
	} else if (op == u"hint"_q) {
		if (auto edit = qobject_cast<QLineEdit*>(widget)) {
			edit->setPlaceholderText(payload.value(u"value"_q).toString());
		}
	} else if (op == u"bitmap"_q) {
		if (auto label = qobject_cast<QLabel*>(widget)) {
			label->setPixmap(CanvasPixmap(int64(payload.value(u"value"_q).toDouble())));
		}
	} else if (op == u"bg"_q) {
		widget->setStyleSheet(QString());
		ApplyBackground(widget, payload.value(u"value"_q).toObject());
	} else if (op == u"padding"_q) {
		const auto padding = payload.value(u"value"_q).toArray();
		if (padding.size() == 4 && widget->layout()) {
			widget->layout()->setContentsMargins(
				padding[0].toInt(), padding[1].toInt(),
				padding[2].toInt(), padding[3].toInt());
		}
	} else if (op == u"orientation"_q) {
		const auto vertical = payload.value(u"value"_q).toInt(0) == 1;
		const auto old = widget->layout();
		const auto padding = old ? old->contentsMargins() : QMargins();
		auto items = std::vector<QPair<QWidget*, QMargins>>();
		if (old) {
			for (auto i = 0; i != old->count(); ++i) {
				const auto item = old->takeAt(0);
				if (item->widget()) {
					items.emplace_back(item->widget(), item->widget()->contentsMargins());
				}
			}
			delete old;
		}
		widget->setProperty("tgPlgVertical", vertical);
		auto layout = widget->property("tgPlgFrame").toBool()
			? static_cast<QBoxLayout*>(new FrameBoxLayout(widget))
			: vertical
			? static_cast<QBoxLayout*>(new QVBoxLayout(widget))
			: static_cast<QBoxLayout*>(new QHBoxLayout(widget));
		layout->setContentsMargins(padding);
		layout->setSpacing(0);
		for (auto &[child, margins] : items) {
			layout->addWidget(child);
		}
		widget->setLayout(layout);
	} else if (op == u"children"_q) {
		RebuildChildren(widget, payload);
	} else if (op == u"animate"_q) {
		RunAnimation(widget, payload);
	} else if (op == u"animate_cancel"_q) {
	} else if (op == u"bring_to_front"_q) {
		widget->raise();
	} else if (op == u"scroll_to"_q) {
		if (auto area = qobject_cast<QScrollArea*>(widget)) {
			area->verticalScrollBar()->setValue(payload.value(u"y"_q).toInt());
		}
	}
}

void EnsureMetrics() {
	QMutexLocker lock(&MetricsMutex);
	if (DpScale > 0.) {
		return;
	}
	const auto window = Core::App().activePrimaryWindow();
	const auto screen = QGuiApplication::primaryScreen();
	const auto size = screen ? screen->availableSize() : QSize(1080, 1920);
	const auto usable = window ? window->widget()->size() : size;
	DpScale = style::ConvertScale(100) / 100.;
	WidthPx = std::min(usable.width(), size.width());
	HeightPx = std::min(usable.height(), size.height());
}

[[nodiscard]] QImage ApplyLightingFilter(
		const QImage &src,
		uint32 mul,
		uint32 add) {
	const auto mulR = int((mul >> 16) & 0xFF);
	const auto mulG = int((mul >> 8) & 0xFF);
	const auto mulB = int(mul & 0xFF);
	const auto addR = int((add >> 16) & 0xFF);
	const auto addG = int((add >> 8) & 0xFF);
	const auto addB = int(add & 0xFF);
	auto img = src.convertToFormat(QImage::Format_ARGB32);
	const auto h = img.height();
	const auto w = img.width();
	for (auto y = 0; y != h; ++y) {
		auto line = reinterpret_cast<QRgb*>(img.scanLine(y));
		for (auto x = 0; x != w; ++x) {
			const auto px = line[x];
			const auto a = qAlpha(px);
			if (a == 0) {
				continue;
			}
			const auto r = std::clamp((qRed(px) * mulR) / 255 + addR, 0, 255);
			const auto g = std::clamp((qGreen(px) * mulG) / 255 + addG, 0, 255);
			const auto b = std::clamp((qBlue(px) * mulB) / 255 + addB, 0, 255);
			line[x] = qRgba(r, g, b, a);
		}
	}
	return std::move(img).convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

[[nodiscard]] QBrush BuildPaintBrush(const QJsonObject &paint, const QColor &color) {
	const auto shader = paint.value(u"shader"_q).toObject();
	if (!shader.isEmpty()) {
		const auto type = shader.value(u"type"_q).toString();
		const auto colors = shader.value(u"colors"_q).toArray();
		const auto stops = shader.value(u"stops"_q).toArray();
		const auto fillStops = [&](QGradient &grad) {
			const auto count = colors.size();
			if (count <= 0) {
				return;
			}
			for (auto i = 0; i != count; ++i) {
				const auto pos = (i < stops.size())
					? std::clamp(stops[i].toDouble(), 0., 1.)
					: ((count > 1) ? (double(i) / double(count - 1)) : 0.);
				grad.setColorAt(pos, FromArgb(qint64(colors[i].toDouble())));
			}
		};
		if (type == u"radial"_q) {
			QRadialGradient grad(
				QPointF(shader.value(u"cx"_q).toDouble(), shader.value(u"cy"_q).toDouble()),
				std::max(shader.value(u"r"_q).toDouble(1.), 0.001));
			fillStops(grad);
			return QBrush(grad);
		} else if (type == u"linear"_q) {
			QLinearGradient grad(
				QPointF(shader.value(u"x0"_q).toDouble(), shader.value(u"y0"_q).toDouble()),
				QPointF(shader.value(u"x1"_q).toDouble(), shader.value(u"y1"_q).toDouble()));
			fillStops(grad);
			return QBrush(grad);
		}
	}
	return QBrush(color);
}

void PaintOps(QPainter &p, const QJsonArray &ops) {
	auto savedDepth = 0;
	for (const auto &value : ops) {
		const auto op = value.toObject();
		const auto name = op.value(u"op"_q).toString();
		if (name == u"save"_q) {
			p.save();
			++savedDepth;
			continue;
		} else if (name == u"restore"_q) {
			if (savedDepth > 0) {
				p.restore();
				--savedDepth;
			}
			continue;
		} else if (name == u"restore_to"_q) {
			const auto target = std::max(0, op.value(u"count"_q).toInt(0));
			while (savedDepth > target) {
				p.restore();
				--savedDepth;
			}
			continue;
		} else if (name == u"translate"_q) {
			p.translate(op.value(u"dx"_q).toDouble(), op.value(u"dy"_q).toDouble());
			continue;
		} else if (name == u"rotate"_q) {
			const auto deg = op.value(u"deg"_q).toDouble();
			const auto px = op.value(u"px"_q).toDouble();
			const auto py = op.value(u"py"_q).toDouble();
			if (px != 0. || py != 0.) {
				p.translate(px, py);
				p.rotate(deg);
				p.translate(-px, -py);
			} else {
				p.rotate(deg);
			}
			continue;
		} else if (name == u"scale"_q) {
			const auto sx = op.value(u"sx"_q).toDouble(1.);
			const auto sy = op.value(u"sy"_q).toDouble(1.);
			const auto px = op.value(u"px"_q).toDouble();
			const auto py = op.value(u"py"_q).toDouble();
			if (px != 0. || py != 0.) {
				p.translate(px, py);
				p.scale(sx, sy);
				p.translate(-px, -py);
			} else {
				p.scale(sx, sy);
			}
			continue;
		} else if (name == u"clip_rect"_q) {
			const auto rect = op.value(u"rect"_q).toArray();
			if (rect.size() == 4) {
				p.setClipRect(QRectF(
					rect[0].toDouble(), rect[1].toDouble(),
					rect[2].toDouble() - rect[0].toDouble(),
					rect[3].toDouble() - rect[1].toDouble()));
			}
			continue;
		} else if (name == u"color"_q) {
			p.fillRect(p.viewport(), FromArgb(qint64(op.value(u"color"_q).toDouble())));
			continue;
		}
		const auto paint = op.value(u"paint"_q).toObject();
		auto color = FromArgb(paint.value(u"color"_q).isDouble()
			? qint64(paint.value(u"color"_q).toDouble())
			: qint64(0xFF000000));
		const auto paintAlpha = paint.contains(u"alpha"_q)
			? std::clamp(paint.value(u"alpha"_q).toInt(255), 0, 255)
			: 255;
		const auto style = paint.value(u"style"_q).toInt(0);
		const auto brush = BuildPaintBrush(paint, color);
		const auto capVal = paint.value(u"stroke_cap"_q).toInt(0);
		const auto cap = (capVal == 1)
			? Qt::RoundCap
			: (capVal == 2)
			? Qt::SquareCap
			: Qt::FlatCap;
		const auto joinVal = paint.value(u"stroke_join"_q).toInt(0);
		const auto join = (joinVal == 1)
			? Qt::RoundJoin
			: (joinVal == 2)
			? Qt::BevelJoin
			: Qt::MiterJoin;
		QPen pen(brush, paint.value(u"stroke_width"_q).toDouble(1.), Qt::SolidLine, cap, join);
		if (style == 1) {
			p.setPen(pen);
			p.setBrush(Qt::NoBrush);
		} else if (style == 2) {
			p.setPen(pen);
			p.setBrush(brush);
		} else {
			p.setPen(Qt::NoPen);
			p.setBrush(brush);
		}
		if (name == u"rrect"_q) {
			const auto rect = op.value(u"rect"_q).toArray();
			p.drawRoundedRect(
				QRectF(
					rect[0].toDouble(), rect[1].toDouble(),
					rect[2].toDouble() - rect[0].toDouble(),
					rect[3].toDouble() - rect[1].toDouble()),
				op.value(u"rx"_q).toDouble(),
				op.value(u"ry"_q).toDouble());
		} else if (name == u"rect"_q) {
			const auto rect = op.value(u"rect"_q).toArray();
			p.drawRect(QRectF(
				rect[0].toDouble(), rect[1].toDouble(),
				rect[2].toDouble() - rect[0].toDouble(),
				rect[3].toDouble() - rect[1].toDouble()));
		} else if (name == u"circle"_q) {
			p.drawEllipse(
				QPointF(op.value(u"cx"_q).toDouble(), op.value(u"cy"_q).toDouble()),
				op.value(u"radius"_q).toDouble(),
				op.value(u"radius"_q).toDouble());
		} else if (name == u"line"_q) {
			const auto from = op.value(u"from"_q).toArray();
			const auto to = op.value(u"to"_q).toArray();
			p.drawLine(
				QPointF(from[0].toDouble(), from[1].toDouble()),
				QPointF(to[0].toDouble(), to[1].toDouble()));
		} else if (name == u"arc"_q) {
			const auto rect = op.value(u"rect"_q).toArray();
			p.drawArc(
				QRectF(
					rect[0].toDouble(), rect[1].toDouble(),
					rect[2].toDouble() - rect[0].toDouble(),
					rect[3].toDouble() - rect[1].toDouble()),
				int(op.value(u"start"_q).toDouble() * 16.),
				int(op.value(u"sweep"_q).toDouble() * 16.));
		} else if (name == u"path"_q) {
			QPainterPath path;
			for (const auto &segVal : op.value(u"segs"_q).toArray()) {
				const auto seg = segVal.toArray();
				if (seg.isEmpty()) {
					continue;
				}
				const auto kind = seg[0].toString();
				if (kind == u"m"_q && seg.size() >= 3) {
					path.moveTo(seg[1].toDouble(), seg[2].toDouble());
				} else if (kind == u"l"_q && seg.size() >= 3) {
					path.lineTo(seg[1].toDouble(), seg[2].toDouble());
				} else if (kind == u"q"_q && seg.size() >= 5) {
					path.quadTo(
						seg[1].toDouble(), seg[2].toDouble(),
						seg[3].toDouble(), seg[4].toDouble());
				} else if (kind == u"c"_q && seg.size() >= 7) {
					path.cubicTo(
						seg[1].toDouble(), seg[2].toDouble(),
						seg[3].toDouble(), seg[4].toDouble(),
						seg[5].toDouble(), seg[6].toDouble());
				} else if (kind == u"rr"_q && seg.size() >= 7) {
					path.addRoundedRect(
						QRectF(
							seg[1].toDouble(), seg[2].toDouble(),
							seg[3].toDouble() - seg[1].toDouble(),
							seg[4].toDouble() - seg[2].toDouble()),
						seg[5].toDouble(), seg[6].toDouble());
				} else if (kind == u"z"_q) {
					path.closeSubpath();
				}
			}
			p.drawPath(path);
		} else if (name == u"text"_q) {
			auto font = QGuiApplication::font();
			font.setPixelSize(int(paint.value(u"text_size"_q).toDouble(16.)));
			font.setBold(paint.value(u"bold"_q).toBool(false));
			p.setFont(font);
			p.setPen(color);
			const auto text = op.value(u"text"_q).toString();
			const auto x = op.value(u"x"_q).toDouble();
			const auto y = op.value(u"y"_q).toDouble();
			const auto align = paint.value(u"text_align"_q).toInt(0);
			const auto width = QFontMetricsF(font).horizontalAdvance(text);
			auto point = QPointF(x, y);
			if (align == 1) {
				point.setX(x - width / 2.);
			} else if (align == 2) {
				point.setX(x - width);
			}
			p.drawText(point, text);
		} else if (name == u"bitmap"_q) {
			const auto bmpId = qint64(op.value(u"bitmap"_q).toDouble());
			auto image = Canvases.get(bmpId);
			const auto cf = paint.value(u"color_filter"_q).toObject();
			if (!image.isNull() && cf.value(u"type"_q).toString() == u"lighting"_q) {
				const auto mul = uint32(qint64(cf.value(u"mul"_q).toDouble())) & 0xFFFFFFu;
				const auto add = uint32(qint64(cf.value(u"add"_q).toDouble())) & 0xFFFFFFu;
				image = Canvases.tinted(image, mul, add, ApplyLightingFilter);
			}
			if (!image.isNull()) {
				const auto prevOpacity = p.opacity();
				if (paintAlpha < 255) {
					p.setOpacity(prevOpacity * (paintAlpha / 255.));
				}
				const auto dst = op.value(u"dst"_q).toArray();
				const auto src = op.value(u"src"_q).toArray();
				if (dst.size() == 4) {
					const auto dstRect = QRectF(
						dst[0].toDouble(), dst[1].toDouble(),
						dst[2].toDouble() - dst[0].toDouble(),
						dst[3].toDouble() - dst[1].toDouble());
					if (src.size() == 4) {
						const auto srcRect = QRectF(
							src[0].toDouble(), src[1].toDouble(),
							src[2].toDouble() - src[0].toDouble(),
							src[3].toDouble() - src[1].toDouble());
						p.drawImage(dstRect, image, srcRect);
					} else {
						p.drawImage(dstRect, image);
					}
				} else {
					p.drawImage(
						QPointF(op.value(u"x"_q).toDouble(), op.value(u"y"_q).toDouble()),
						image);
				}
				if (paintAlpha < 255) {
					p.setOpacity(prevOpacity);
				}
			}
		}
	}
	while (savedDepth > 0) {
		p.restore();
		--savedDepth;
	}
}

[[nodiscard]] int64 ColorByName(const QString &name) {
	const auto mapped = (name == u"windowFg"_q)
		? st::windowFg
		: (name == u"windowSubFg"_q)
		? st::windowSubTextFg
		: (name == u"windowActiveTextFg"_q)
		? st::windowActiveTextFg
		: (name == u"windowBg"_q)
		? st::windowBg
		: st::windowFg;
	const auto c = mapped->c;
	return int64((uint32(c.alpha()) << 24)
		| (uint32(c.red()) << 16)
		| (uint32(c.green()) << 8)
		| uint32(c.blue()));
}

void PlaceOverlay(OverlayEntry &entry) {
	const auto frame = entry.frame.data();
	const auto holder = entry.holder.data();
	if (!frame || !holder || !frame->parentWidget()) {
		return;
	}
	const auto outer = frame->parentWidget()->size();
	const auto width = (entry.width > 0)
		? std::min(entry.width, outer.width())
		: (entry.width == -1)
		? outer.width()
		: std::min(
			outer.width(),
			std::max(holder->naturalWidth(outer.width()), 1));
	holder->resizeToWidth(width);
	const auto height = (entry.height > 0)
		? std::min(entry.height, outer.height())
		: (entry.height == -1)
		? outer.height()
		: std::min(holder->height(), outer.height());
	const auto horizontal = entry.gravity & 0x07;
	const auto vertical = entry.gravity & 0x70;
	const auto left = (horizontal == 0x03)
		? entry.x
		: (horizontal == 0x05)
		? (outer.width() - width - entry.x)
		: ((outer.width() - width) / 2 + entry.x);
	const auto top = (vertical == 0x30)
		? entry.y
		: (vertical == 0x50)
		? (outer.height() - height - entry.y)
		: ((outer.height() - height) / 2 + entry.y);
	frame->setGeometry(
		std::clamp(left, 0, std::max(outer.width() - width, 0)),
		std::clamp(top, 0, std::max(outer.height() - height, 0)),
		width,
		height);
	holder->setGeometry(0, 0, width, std::max(holder->height(), height));
	frame->raise();
}

void ReadOverlayGeometry(OverlayEntry &entry, const QJsonObject &data) {
	entry.x = int(data.value(u"x"_q).toDouble());
	entry.y = int(data.value(u"y"_q).toDouble());
	entry.width = int(data.value(u"width"_q).toDouble(-2));
	entry.height = int(data.value(u"height"_q).toDouble(-2));
	entry.gravity = int(data.value(u"gravity"_q).toDouble());
}

}

bool FillBox(not_null<Ui::GenericBox*> box, int64 id, const QJsonObject &rootJson) {
	EnsureMetrics();
	auto root = BuildNode(rootJson, nullptr);
	if (!root) {
		return false;
	}
	Sheets[id].root = root;
	auto holder = object_ptr<SheetHolder>(new SheetHolder(box));
	const auto holderRaw = holder.data();
	holderRaw->setContent(root);
	box->addRow(std::move(holder), QMargins());
	Sheets[id].holder = holderRaw;
	Sheets[id].close = crl::guard(holderRaw, [=] {
		box->closeBox();
	});
	QObject::connect(holderRaw, &QObject::destroyed, [=] {
		TgPlugins::Plugins::Call(u"event"_q, QJsonObject{
			{ u"type"_q, u"sheet_closed"_q },
			{ u"id"_q, double(id) },
		});
		Sheets.erase(id);
	});
	return true;
}

void ShowOverlay(const QString &payload) {
	const auto data = QJsonDocument::fromJson(payload.toUtf8()).object();
	const auto id = int64(data.value(u"id"_q).toDouble());
	const auto rootJson = data.value(u"root"_q).toObject();
	crl::on_main([=] {
		const auto controller = ActiveController();
		if (!controller) {
			return;
		}
		const auto body = controller->widget()->bodyWidget();
		if (!body) {
			return;
		}
		EnsureMetrics();
		auto root = BuildNode(rootJson, nullptr);
		if (!root) {
			return;
		}
		if (const auto old = Overlays.find(id); old != Overlays.end()) {
			delete old->second.frame.data();
			Overlays.erase(old);
		}
		const auto frame = Ui::CreateChild<Ui::RpWidget>(body);
		const auto holder = Ui::CreateChild<SheetHolder>(frame);
		holder->setContent(root);
		auto &entry = Overlays[id];
		entry.frame = frame;
		entry.holder = holder;
		ReadOverlayGeometry(entry, data);
		body->sizeValue() | rpl::on_next([=] {
			if (const auto i = Overlays.find(id); i != Overlays.end()) {
				PlaceOverlay(i->second);
			}
		}, frame->lifetime());
		QObject::connect(frame, &QObject::destroyed, [=] {
			Overlays.erase(id);
			TgPlugins::Plugins::Call(u"event"_q, QJsonObject{
				{ u"type"_q, u"sheet_closed"_q },
				{ u"id"_q, double(id) },
			});
		});
		frame->show();
		holder->show();
		PlaceOverlay(entry);
	});
}

void UpdateOverlay(const QString &payload) {
	const auto data = QJsonDocument::fromJson(payload.toUtf8()).object();
	const auto id = int64(data.value(u"id"_q).toDouble());
	crl::on_main([=] {
		if (const auto i = Overlays.find(id); i != Overlays.end()) {
			ReadOverlayGeometry(i->second, data);
			PlaceOverlay(i->second);
		}
	});
}

void RemoveOverlay(int64 id) {
	crl::on_main([=] {
		if (const auto i = Overlays.find(id); i != Overlays.end()) {
			delete i->second.frame.data();
		}
	});
}

void ShowSheet(const QString &payload) {
	const auto data = QJsonDocument::fromJson(payload.toUtf8()).object();
	const auto id = int64(data.value(u"id"_q).toDouble());
	const auto rootJson = data.value(u"root"_q).toObject();
	const auto title = data.value(u"title"_q).toString();
	crl::on_main([=] {
		const auto controller = ActiveController();
		if (!controller) {
			return;
		}
		EnsureMetrics();
		auto root = BuildNode(rootJson, nullptr);
		if (!root) {
			return;
		}
		Sheets[id].root = root;
		const auto width = SheetWidth();
		controller->show(Box([=](not_null<Ui::GenericBox*> box) {
			box->setNoContentMargin(true);
			box->setWidth(width);
			if (!title.isEmpty()) {
				box->setTitle(rpl::single(title));
			}
			auto holder = object_ptr<SheetHolder>(new SheetHolder(box));
			const auto holderRaw = holder.data();
			holderRaw->setContent(root);
			box->addRow(std::move(holder), QMargins());
			Sheets[id].holder = holderRaw;
			Sheets[id].close = crl::guard(holderRaw, [=] {
				box->closeBox();
			});
			QObject::connect(holderRaw, &QObject::destroyed, [=] {
				LOG(("PluginViews: sheet holder destroyed id=%1").arg(id));
				TgPlugins::Plugins::Call(u"event"_q, QJsonObject{
					{ u"type"_q, u"sheet_closed"_q },
					{ u"id"_q, double(id) },
				});
				Sheets.erase(id);
			});
			for (const auto delay : { 100, 1000, 4000 }) {
				QTimer::singleShot(delay, crl::guard(holderRaw, [=] {
					LOG(("PluginViews: sheet check id=%1 delay=%2"
						" holder=%3x%4 pos=%5,%6 visible=%7 root=%8x%9"
						" window=%10x%11").arg(
							id
						).arg(delay
						).arg(holderRaw->width()
						).arg(holderRaw->height()
						).arg(holderRaw->x()
						).arg(holderRaw->y()
						).arg(holderRaw->isVisible()
						).arg(root->width()
						).arg(root->height()
						).arg(holderRaw->window()->width()
						).arg(holderRaw->window()->height()));
				}));
			}
		}));
	});
}

void Update(const QString &payload) {
	const auto data = QJsonDocument::fromJson(payload.toUtf8()).object();
	crl::on_main([=] {
		ApplyUpdate(data);
		for (auto &pair : Sheets) {
			if (pair.second.holder && pair.second.root) {
				pair.second.holder->remeasure();
			}
		}
		for (auto &pair : Overlays) {
			PlaceOverlay(pair.second);
		}
	});
}

void DismissSheet(int64 id) {
	crl::on_main([=] {
		const auto it = Sheets.find(id);
		if (it != Sheets.end() && it->second.close) {
			it->second.close();
		}
		Sheets.erase(id);
	});
}

void RenderCanvas(int64 id, int width, int height, const QString &ops) {
	if (width <= 0 || height <= 0 || width > 8192 || height > 8192) {
		return;
	}
	auto image = QImage(width, height, QImage::Format_ARGB32_Premultiplied);
	if (image.isNull()) {
		return;
	}
	image.fill(Qt::transparent);
	{
		QPainter p(&image);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		PaintOps(p, QJsonDocument::fromJson(ops.toUtf8()).array());
	}
	Canvases.put(id, std::move(image));
}

void DrawBitmapOps(int64 id, int width, int height, const QString &ops) {
	if (width <= 0 || height <= 0 || width > 8192 || height > 8192) {
		return;
	}
	auto image = Canvases.get(id);
	if (image.isNull()) {
		image = QImage(width, height, QImage::Format_ARGB32_Premultiplied);
		if (image.isNull()) {
			return;
		}
		image.fill(Qt::transparent);
	} else if (image.format() != QImage::Format_ARGB32_Premultiplied) {
		image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	}
	{
		QPainter p(&image);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		PaintOps(p, QJsonDocument::fromJson(ops.toUtf8()).array());
	}
	Canvases.put(id, std::move(image));
}

void ScaleBitmap(int64 srcId, int64 dstId, int width, int height) {
	if (width <= 0 || height <= 0 || width > 4096 || height > 4096) {
		return;
	}
	const auto src = Canvases.get(srcId);
	if (src.isNull()) {
		return;
	}
	auto scaled = src.scaled(
		width,
		height,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	Canvases.put(dstId, std::move(scaled));
}

void FreeBitmap(int64 id) {
	Canvases.remove(id);
}

void CopyBitmap(int64 srcId, int64 dstId) {
	Canvases.copy(srcId, dstId);
}

void BlurBitmap(int64 id, int radius) {
	const auto img = Canvases.get(id);
	const auto r = std::clamp(radius, 1, 60);
	const auto origSize = img.size();
	if (origSize.width() < 2 || origSize.height() < 2) {
		return;
	}
	auto work = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	auto downScale = 1.;
	if (std::max(work.width(), work.height()) > 240) {
		downScale = 240. / double(std::max(work.width(), work.height()));
		work = work.scaled(
			std::max(16, int(work.width() * downScale)),
			std::max(16, int(work.height() * downScale)),
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation);
	}
	const auto w = work.width();
	const auto h = work.height();
	const auto scaledR = std::max(1, int(std::round(r * downScale)));
	auto bufA = std::vector<QRgb>(size_t(w) * size_t(h));
	auto bufB = std::vector<QRgb>(size_t(w) * size_t(h));
	for (auto y = 0; y < h; ++y) {
		memcpy(bufA.data() + size_t(y) * size_t(w), work.constScanLine(y), size_t(w) * sizeof(QRgb));
	}
	for (auto pass = 0; pass < 3; ++pass) {
		BoxBlurHorizontal(bufA.data(), bufB.data(), w, h, scaledR);
		BoxBlurVertical(bufB.data(), bufA.data(), w, h, scaledR);
	}
	for (auto y = 0; y < h; ++y) {
		memcpy(work.scanLine(y), bufA.data() + size_t(y) * size_t(w), size_t(w) * sizeof(QRgb));
	}
	if (work.size() != origSize) {
		work = work.scaled(origSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
	}
	Canvases.put(id, std::move(work));
}

uint32 GetBitmapPixel(int64 id, int x, int y) {
	const auto img = Canvases.get(id);
	if (x < 0 || y < 0 || x >= img.width() || y >= img.height()) {
		return 0;
	}
	return uint32(img.pixel(x, y));
}

int64 RegisterNativeBitmap(const QImage &image) {
	if (image.isNull() || image.width() <= 0 || image.height() <= 0) {
		return 0;
	}
	auto work = image;
	if (std::max(work.width(), work.height()) > 420) {
		work = work.scaled(420, 420, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	}
	if (work.format() != QImage::Format_ARGB32_Premultiplied) {
		work = work.convertToFormat(QImage::Format_ARGB32_Premultiplied);
	}
	const auto id = --NextNativeBitmapId;
	if (work.isNull()) {
		return 0;
	}
	Canvases.put(id, std::move(work));
	return id;
}

void SetDrawOverlay(const QString &ops) {
	const auto parsed = QJsonDocument::fromJson(ops.toUtf8()).array();
	crl::on_main([parsed] {
		const auto controller = ActiveController();
		const auto body = controller ? controller->widget()->bodyWidget() : nullptr;
		if (!body) {
			return;
		}
		if (!ActiveDrawOverlay || ActiveDrawOverlayHost != body) {
			delete ActiveDrawOverlay.data();
			ActiveDrawOverlay = new DrawOverlayWidget(body);
			ActiveDrawOverlayHost = body;
		}
		ActiveDrawOverlay->setFrame(parsed);
	});
}

void ClearDrawOverlay() {
	Canvases.clearTints();
	crl::on_main([] {
		if (!ActiveDrawOverlay) {
			return;
		}
		ActiveDrawOverlay->clearOps();
		if (!ActiveDrawOverlay->hasRipples()) {
			delete ActiveDrawOverlay.data();
			ActiveDrawOverlay = nullptr;
			ActiveDrawOverlayHost = nullptr;
		}
	});
}

void TriggerRipple(double x, double y, double intensity) {
	crl::on_main([=] {
		const auto controller = ActiveController();
		const auto body = controller ? controller->widget()->bodyWidget() : nullptr;
		if (!body) {
			return;
		}
		if (!ActiveDrawOverlay || ActiveDrawOverlayHost != body) {
			delete ActiveDrawOverlay.data();
			ActiveDrawOverlay = new DrawOverlayWidget(body);
			ActiveDrawOverlayHost = body;
		}
		ActiveDrawOverlay->addRipple(x, y, intensity);
	});
}

void SetMediaGlowFrame(int width, int height, const QString &ops) {
	if (width <= 0 || height <= 0) {
		return;
	}
	const auto parsed = QJsonDocument::fromJson(ops.toUtf8()).array();
	if (parsed.isEmpty()) {
		ClearMediaGlow();
		return;
	}
	const auto maxSide = 480;
	const auto scale = std::min(1., double(maxSide) / double(std::max(width, height)));
	const auto outW = std::max(32, int(std::round(width * scale)));
	const auto outH = std::max(32, int(std::round(height * scale)));
	auto image = QImage(outW, outH, QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	{
		QPainter p(&image);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		if (scale < 1.) {
			p.scale(double(outW) / double(width), double(outH) / double(height));
		}
		PaintOps(p, parsed);
	}
	{
		QMutexLocker lock(&MediaGlowMutex);
		MediaGlowCachedImage = std::move(image);
	}
	crl::on_main([] {
		if (MediaGlowRepaintGuard && MediaGlowRepaintFn) {
			MediaGlowRepaintFn();
		}
	});
}

void ClearMediaGlow() {
	{
		QMutexLocker lock(&MediaGlowMutex);
		MediaGlowCachedImage = QImage();
	}
	crl::on_main([] {
		if (MediaGlowRepaintGuard && MediaGlowRepaintFn) {
			MediaGlowRepaintFn();
		}
	});
}

QImage MediaGlowImage() {
	QMutexLocker lock(&MediaGlowMutex);
	return MediaGlowCachedImage;
}

void SetMediaGlowRepaint(QObject *guard, Fn<void()> repaint) {
	MediaGlowRepaintGuard = guard;
	MediaGlowRepaintFn = std::move(repaint);
}

MessageMotionState BeginMessageMotion(
		QWidget *owner,
		uint64 historyKey,
		uint64 itemKey,
		bool out,
		bool isGroup,
		bool isRecent,
		int width,
		int top,
		int height) {
	MessageMotionState result;
	if (!owner || !itemKey) {
		return result;
	}
	const auto cfg = TgPlugins::Plugins::GetMessageMotionConfig();
	if (!cfg.enabled) {
		return result;
	}
	const auto now = crl::now();
	auto &state = MotionOwners[owner];
	if (!state.timer) {
		auto timer = new QTimer(owner);
		timer->setTimerType(Qt::PreciseTimer);
		timer->setInterval(16);
		QObject::connect(timer, &QTimer::timeout, owner, [owner, timer] {
			const auto it = MotionOwners.find(owner);
			if (it == MotionOwners.end()) {
				timer->stop();
				return;
			}
			auto &active = it->second.active;
			const auto now = crl::now();
			const auto enabled = owner->isVisible()
				&& TgPlugins::Plugins::HasMessageMotion();
			auto dirty = QRegion();
			for (auto i = active.begin(); i != active.end();) {
				const auto &entry = i->second;
				const auto elapsed = now - entry.startedMs - entry.delayMs;
				if (!enabled || elapsed >= 0) {
					dirty += entry.bounds;
				}
				if (!enabled || elapsed >= entry.duration()) {
					i = active.erase(i);
				} else {
					++i;
				}
			}
			if (active.empty()) {
				timer->stop();
			}
			if (!dirty.isEmpty() && owner->isVisible()) {
				owner->update(dirty);
			}
		});
		QObject::connect(owner, &QObject::destroyed, [owner] {
			MotionOwners.erase(owner);
		});
		state.timer = timer;
	}
	if (state.historyKey != historyKey) {
		state.historyKey = historyKey;
		state.seen.clear();
		state.active.clear();
		state.cascadeUntilMs = now + 240;
		state.cascadeCount = 0;
	}
	if (!state.seen.contains(itemKey)) {
		if (state.seen.size() > 4000) {
			state.seen.clear();
		}
		state.seen.emplace(itemKey);
		static constexpr double kFactors[3] = { 0.75, 1.0, 1.35 };
		int chosenStyle = 0;
		int chosenSpeed = 1;
		int delayMs = 0;
		if (now <= state.cascadeUntilMs) {
			if (cfg.cascade && state.cascadeCount < 14) {
				chosenStyle = out ? cfg.outStyle : cfg.inStyle;
				chosenSpeed = out ? cfg.outSpeed : cfg.inSpeed;
				delayMs = state.cascadeCount * 28;
				++state.cascadeCount;
			}
		} else if (isRecent) {
			chosenStyle = out ? cfg.outStyle : cfg.inStyle;
			chosenSpeed = out ? cfg.outSpeed : cfg.inSpeed;
		} else {
			chosenStyle = cfg.scrollStyle;
			chosenSpeed = cfg.scrollSpeed;
		}
		if (isGroup && chosenStyle != 0) {
			chosenStyle = 4;
		}
		if (chosenStyle >= 1 && chosenStyle <= 4) {
			const auto factor = kFactors[std::clamp(chosenSpeed, 0, 2)];
			state.active[itemKey] = MotionEntry{
				.startedMs = now,
				.delayMs = delayMs,
				.style = chosenStyle,
				.factor = factor,
				.out = out,
			};
			if (state.timer && !state.timer->isActive()) {
				state.timer->start();
			}
		}
	}
	const auto it = state.active.find(itemKey);
	if (it == state.active.end()) {
		return result;
	}
	auto &entry = it->second;
	const auto margin = (entry.style == 1) ? height / 20 + 1 : 0;
	entry.bounds = QRect(0, top - margin, width, height + 2 * margin);
	const auto elapsed = double(now - entry.startedMs - entry.delayMs);
	if (elapsed < 0.) {
		result.active = true;
		result.alpha = 0.;
		return result;
	}
	const auto f = entry.factor;
	auto done = false;
	result.active = true;
	if (entry.style == 1) {
		const auto scaleDur = entry.duration();
		const auto alphaDur = 160. * f;
		const auto ts = std::clamp(elapsed / scaleDur, 0., 1.);
		const auto ta = std::clamp(elapsed / alphaDur, 0., 1.);
		result.scale = 0.55 + 0.45 * MotionSpringPop(ts);
		result.alpha = MotionEaseOut(ta);
		result.pivotX = entry.out ? (width * 0.92) : (width * 0.08);
		result.pivotY = height * 0.85;
		done = (elapsed >= scaleDur);
	} else if (entry.style == 2) {
		const auto scaleDur = entry.duration();
		const auto alphaDur = 240. * f;
		const auto ts = std::clamp(elapsed / scaleDur, 0., 1.);
		const auto ta = std::clamp(elapsed / alphaDur, 0., 1.);
		result.scale = 0.92 + 0.08 * MotionEaseOutQuint(ts);
		result.alpha = MotionEaseOut(ta);
		result.pivotX = width * 0.5;
		result.pivotY = height * 0.85;
		done = (elapsed >= scaleDur);
	} else if (entry.style == 3) {
		const auto slideDur = entry.duration();
		const auto alphaDur = 200. * f;
		const auto ts = std::clamp(elapsed / slideDur, 0., 1.);
		const auto ta = std::clamp(elapsed / alphaDur, 0., 1.);
		const auto shift = std::min(48., width * 0.18);
		const auto startX = entry.out ? shift : -shift;
		result.offsetX = startX * (1. - MotionEaseOutQuint(ts));
		result.alpha = MotionEaseOut(ta);
		done = (elapsed >= slideDur);
	} else {
		const auto fadeDur = entry.duration();
		const auto ta = std::clamp(elapsed / fadeDur, 0., 1.);
		result.alpha = MotionEaseOut(ta);
		done = (elapsed >= fadeDur);
	}
	if (done) {
		state.active.erase(it);
		if (state.active.empty() && state.timer) {
			state.timer->stop();
		}
		result.active = false;
		result.alpha = 1.;
		result.scale = 1.;
		result.offsetX = 0.;
	}
	return result;
}

void ResetMessageMotion(QWidget *owner) {
	if (!owner) {
		return;
	}
	if (const auto it = MotionOwners.find(owner); it != MotionOwners.end()) {
		it->second.seen.clear();
		it->second.active.clear();
		it->second.historyKey = 0;
		if (it->second.timer) {
			it->second.timer->stop();
		}
	}
}

namespace {

class ComposeAnimOverlay final : public QWidget {
public:
	explicit ComposeAnimOverlay(QTextEdit *edit)
	: QWidget(edit->viewport())
	, _edit(edit)
	, _lastText(edit->toPlainText()) {
		setAttribute(Qt::WA_TransparentForMouseEvents, true);
		setAttribute(Qt::WA_NoSystemBackground, true);
		setAttribute(Qt::WA_TranslucentBackground, true);
		setGeometry(edit->viewport()->rect());
		edit->viewport()->installEventFilter(this);
		_clock.start();
		_timer.setInterval(16);
		connect(&_timer, &QTimer::timeout, this, [=] {
			tick();
		});
		if (const auto doc = edit->document()) {
			connect(doc, &QTextDocument::contentsChange, this, [=](int pos, int removed, int added) {
				onContentsChange(pos, removed, added);
			});
		}
		connect(edit, &QTextEdit::cursorPositionChanged, this, [=] {
			onCursorMoved();
		});
		hide();
	}

	void triggerBurst() {
		const auto cfg = TgPlugins::Plugins::GetTextAnimationConfig();
		if (!cfg.enabled || !cfg.burst || !_edit) {
			return;
		}
		const auto now = double(_clock.elapsed());
		const auto r = _edit->cursorRect();
		const auto cx = std::clamp(double(r.center().x()), 8., double(std::max(16, width() - 8)));
		const auto cy = std::clamp(double(r.center().y()), 8., double(std::max(16, height() - 8)));
		spawnParticles(cx, cy, std::max(8, cfg.amount * 2), cfg.style, now, 1.5);
		ensureRunning();
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override {
		if (watched == parentWidget() && event->type() == QEvent::Resize) {
			setGeometry(parentWidget()->rect());
		}
		return QWidget::eventFilter(watched, event);
	}

	void paintEvent(QPaintEvent *) override {
		const auto cfg = TgPlugins::Plugins::GetTextAnimationConfig();
		if (!cfg.enabled || !_edit) {
			return;
		}
		const auto now = double(_clock.elapsed());
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::TextAntialiasing, true);
		const auto accent = resolveAccent(cfg.caretColor, now);
		const auto textFg = st::windowFg->c;

		for (const auto &g : _glyphs) {
			const auto t = std::clamp((now - g.born) / std::max(60., double(cfg.duration)), 0., 1.);
			const auto e = applyEase(t, cfg.easing);
			p.save();
			p.setFont(_edit->font());
			const auto cx = g.rect.center().x();
			const auto cy = g.rect.center().y();
			const auto dy = cfg.slide ? (1. - e) * 10. : 0.;
			const auto sc = cfg.scale ? (0.45 + 0.55 * e) : (0.85 + 0.15 * e);
			const auto rot = cfg.rotate ? (1. - e) * -14. : 0.;
			p.translate(cx, cy + dy);
			if (rot != 0.) {
				p.rotate(rot);
			}
			p.scale(sc, sc);
			p.translate(-cx, -cy);
			if (cfg.blur && t < 0.65) {
				auto glow = accent;
				glow.setAlphaF((1. - t / 0.65) * 0.45);
				p.setPen(glow);
				p.drawText(g.rect.adjusted(-1, 0, 1, 0), Qt::AlignLeft | Qt::AlignVCenter, g.text);
			}
			auto fg = textFg;
			fg.setAlphaF(std::min(1., e * 1.15) * (1. - t * 0.85));
			p.setPen(fg);
			p.drawText(g.rect, Qt::AlignLeft | Qt::AlignVCenter, g.text);
			p.restore();
		}

		for (const auto &gh : _ghosts) {
			const auto t = std::clamp((now - gh.born) / std::max(80., double(cfg.duration)), 0., 1.);
			const auto inv = 1. - t;
			p.save();
			p.setFont(_edit->font());
			const auto cx = gh.rect.center().x();
			const auto cy = gh.rect.center().y();
			p.translate(cx, cy - t * 14.);
			const auto sc = 1. - t * 0.25;
			p.scale(sc, sc);
			p.translate(-cx, -cy);
			auto fg = textFg;
			fg.setAlphaF(inv * inv * 0.7);
			p.setPen(fg);
			p.drawText(gh.rect, Qt::AlignLeft | Qt::AlignVCenter, gh.text);
			p.restore();
		}

		for (const auto &pt : _particles) {
			const auto t = std::clamp((now - pt.born) / pt.life, 0., 1.);
			const auto inv = 1. - t;
			const auto dt = (now - pt.born) / 1000.;
			const auto px = pt.x + pt.vx * dt;
			const auto py = pt.y + pt.vy * dt + 140. * dt * dt;
			auto col = pt.color;
			col.setAlphaF(inv * 0.85);
			p.setPen(Qt::NoPen);
			p.setBrush(col);
			const auto rad = std::max(1., pt.radius * (0.35 + 0.65 * inv));
			if (cfg.style == 1) {
				p.drawRect(QRectF(px - rad, py - rad, rad * 2., rad * 2.));
			} else if (cfg.style == 2) {
				QPainterPath star;
				star.moveTo(px, py - rad * 1.5);
				star.lineTo(px + rad * 0.5, py - rad * 0.5);
				star.lineTo(px + rad * 1.5, py);
				star.lineTo(px + rad * 0.5, py + rad * 0.5);
				star.lineTo(px, py + rad * 1.5);
				star.lineTo(px - rad * 0.5, py + rad * 0.5);
				star.lineTo(px - rad * 1.5, py);
				star.lineTo(px - rad * 0.5, py - rad * 0.5);
				star.closeSubpath();
				p.drawPath(star);
			} else {
				p.drawEllipse(QPointF(px, py), rad, rad);
			}
		}

		if (cfg.caret && _hasCaret && _edit->hasFocus()) {
			if (cfg.trail) {
				for (const auto &tr : _trail) {
					const auto age = std::clamp((now - tr.born) / 220., 0., 1.);
					auto c = accent;
					c.setAlphaF((1. - age) * 0.32);
					p.setPen(Qt::NoPen);
					p.setBrush(c);
					p.drawRoundedRect(QRectF(tr.x, tr.y + 2., 2.2, std::max(8., tr.h - 4.)), 1.1, 1.1);
				}
			}
			const auto stretch = cfg.liquid ? std::min(10., std::abs(_caretVelX) * 0.35) : 0.;
			const auto cw = (cfg.caretShape == 1) ? 6. : (cfg.caretShape == 2 ? 3.2 : 2.2);
			const auto blinkAlpha = cfg.blink
				? (0.45 + 0.55 * std::abs(std::cos(now * 0.003)))
				: 1.;
			auto caretCol = accent;
			caretCol.setAlphaF(std::clamp(blinkAlpha, 0.25, 1.));
			p.setPen(Qt::NoPen);
			p.setBrush(caretCol);
			const auto left = _caretX - (stretch > 0. && _caretVelX > 0. ? stretch : 0.);
			p.drawRoundedRect(
				QRectF(left, _caretY + 1., cw + stretch, std::max(10., _caretH - 2.)),
				(cw + stretch) * 0.4,
				(cw + stretch) * 0.4);
		}
	}

private:
	struct GlyphItem {
		QString text;
		QRectF rect;
		double born = 0.;
	};
	struct ParticleItem {
		double x = 0.;
		double y = 0.;
		double vx = 0.;
		double vy = 0.;
		double radius = 2.;
		double born = 0.;
		double life = 420.;
		QColor color;
	};
	struct TrailItem {
		double x = 0.;
		double y = 0.;
		double h = 16.;
		double born = 0.;
	};

	static double applyEase(double t, int easing) {
		const auto inv = 1. - t;
		if (easing == 1) {
			return 1. - inv * inv * inv * inv;
		}
		if (easing == 2) {
			const auto s = 1.70158;
			const auto u = t - 1.;
			return 1. + (s + 1.) * u * u * u + s * u * u;
		}
		return 1. - inv * inv * inv;
	}

	QColor resolveAccent(int mode, double now) const {
		if (mode == 2) {
			return QColor::fromHsv(int(now * 0.12) % 360, 200, 245);
		}
		if (mode == 1) {
			return st::windowFg->c;
		}
		return st::windowActiveTextFg->c;
	}

	void spawnParticles(double x, double y, int count, int style, double now, double speedScale) {
		const auto base = resolveAccent(0, now);
		for (auto i = 0; i < count && _particles.size() < 96; ++i) {
			_seed = _seed * 1664525u + 1013904223u;
			const auto u1 = double((_seed >> 8) & 0xFFFF) / 65535.;
			_seed = _seed * 1664525u + 1013904223u;
			const auto u2 = double((_seed >> 8) & 0xFFFF) / 65535.;
			const auto angle = u1 * 6.28318530718;
			const auto spd = (35. + u2 * 85.) * speedScale;
			auto col = base;
			if (style == 2) {
				col = QColor::fromHsv((int(u1 * 360.) + int(now * 0.1)) % 360, 210, 250);
			}
			_particles.push_back({
				x,
				y,
				std::cos(angle) * spd,
				std::sin(angle) * spd - 35.,
				1.6 + u2 * 2.2,
				now,
				320. + u2 * 240.,
				col,
			});
		}
	}

	void onContentsChange(int pos, int removed, int added) {
		if (!_edit) {
			return;
		}
		const auto cfg = TgPlugins::Plugins::GetTextAnimationConfig();
		if (!cfg.enabled) {
			_lastText.clear();
			_timer.stop();
			hide();
			return;
		}
		const auto current = _edit->toPlainText();
		const auto now = double(_clock.elapsed());
		if (removed > 0 && removed <= 24 && cfg.ghosts && pos >= 0 && pos < _lastText.size()) {
			const auto snippet = _lastText.mid(pos, std::min(removed, int(_lastText.size()) - pos)).trimmed();
			if (!snippet.isEmpty()) {
				const auto r = _edit->cursorRect();
				const auto fm = QFontMetricsF(_edit->font());
				const auto w = std::max(8., fm.horizontalAdvance(snippet));
				_ghosts.push_back({ snippet, QRectF(r.left(), r.top(), w + 4., r.height()), now });
				if (_ghosts.size() > 24) {
					_ghosts.erase(_ghosts.begin());
				}
			}
		}
		if (added > 0 && added <= 16 && pos >= 0 && pos < current.size()) {
			const auto snippet = current.mid(pos, std::min(added, int(current.size()) - pos));
			if (!snippet.trimmed().isEmpty()) {
				auto cursor = _edit->textCursor();
				cursor.setPosition(std::min(pos, int(current.size())));
				const auto r = _edit->cursorRect(cursor);
				const auto fm = QFontMetricsF(_edit->font());
				const auto w = std::max(8., fm.horizontalAdvance(snippet));
				_glyphs.push_back({ snippet, QRectF(r.left(), r.top(), w + 4., r.height()), now });
				if (_glyphs.size() > 32) {
					_glyphs.erase(_glyphs.begin());
				}
				if (cfg.particles) {
					spawnParticles(r.left() + w * 0.5, r.center().y(), cfg.amount, cfg.style, now, 1.);
				}
			}
		}
		_lastText = current;
		onCursorMoved();
		ensureRunning();
	}

	void onCursorMoved() {
		if (!_edit) {
			return;
		}
		const auto cfg = TgPlugins::Plugins::GetTextAnimationConfig();
		if (!cfg.enabled) {
			return;
		}
		const auto r = _edit->cursorRect();
		_targetCaretX = double(r.left());
		_targetCaretY = double(r.top());
		_targetCaretH = double(std::max(12, r.height()));
		if (!_hasCaret) {
			_caretX = _targetCaretX;
			_caretY = _targetCaretY;
			_caretH = _targetCaretH;
			_hasCaret = true;
		}
		ensureRunning();
	}

	void ensureRunning() {
		if (!isVisible()) {
			setGeometry(parentWidget()->rect());
			show();
			raise();
		}
		if (!_timer.isActive()) {
			_timer.start();
		}
		update();
	}

	void tick() {
		const auto cfg = TgPlugins::Plugins::GetTextAnimationConfig();
		if (!cfg.enabled || !_edit) {
			_glyphs.clear();
			_ghosts.clear();
			_particles.clear();
			_trail.clear();
			_timer.stop();
			hide();
			return;
		}
		const auto now = double(_clock.elapsed());
		const auto dur = std::max(60., double(cfg.duration));
		_glyphs.erase(std::remove_if(_glyphs.begin(), _glyphs.end(), [=](const GlyphItem &g) {
			return (now - g.born) >= dur;
		}), _glyphs.end());
		_ghosts.erase(std::remove_if(_ghosts.begin(), _ghosts.end(), [=](const GlyphItem &g) {
			return (now - g.born) >= dur;
		}), _ghosts.end());
		_particles.erase(std::remove_if(_particles.begin(), _particles.end(), [=](const ParticleItem &pt) {
			return (now - pt.born) >= pt.life;
		}), _particles.end());
		_trail.erase(std::remove_if(_trail.begin(), _trail.end(), [=](const TrailItem &tr) {
			return (now - tr.born) >= 220.;
		}), _trail.end());

		auto caretMoving = false;
		if (cfg.caret && _hasCaret) {
			const auto k = std::clamp(double(cfg.caretSpeed) / 100., 0.12, 0.75);
			const auto dx = _targetCaretX - _caretX;
			const auto dy = _targetCaretY - _caretY;
			_caretVelX = dx;
			if (std::abs(dx) > 0.35 || std::abs(dy) > 0.35) {
				if (cfg.trail && std::abs(dx) > 1.5) {
					_trail.push_back({ _caretX, _caretY, _caretH, now });
					if (_trail.size() > 16) {
						_trail.erase(_trail.begin());
					}
				}
				_caretX += dx * k;
				_caretY += dy * k;
				_caretH += (_targetCaretH - _caretH) * k;
				caretMoving = true;
			} else {
				_caretX = _targetCaretX;
				_caretY = _targetCaretY;
				_caretH = _targetCaretH;
				_caretVelX = 0.;
			}
		}

		if (_glyphs.empty() && _ghosts.empty() && _particles.empty() && _trail.empty() && !caretMoving) {
			_timer.stop();
			if (!cfg.caret || !_edit->hasFocus()) {
				hide();
			}
		}
		update();
	}

	QPointer<QTextEdit> _edit;
	QString _lastText;
	QElapsedTimer _clock;
	QTimer _timer;
	std::vector<GlyphItem> _glyphs;
	std::vector<GlyphItem> _ghosts;
	std::vector<ParticleItem> _particles;
	std::vector<TrailItem> _trail;
	bool _hasCaret = false;
	double _caretX = 0.;
	double _caretY = 0.;
	double _caretH = 16.;
	double _targetCaretX = 0.;
	double _targetCaretY = 0.;
	double _targetCaretH = 16.;
	double _caretVelX = 0.;
	uint32 _seed = 2463534242u;
};

std::vector<QPointer<ComposeAnimOverlay>> ComposeOverlays;

}

void AttachComposeAnimation(QWidget *fieldWidget) {
	if (!fieldWidget) {
		return;
	}
	auto *edit = qobject_cast<QTextEdit*>(fieldWidget);
	if (!edit) {
		edit = fieldWidget->findChild<QTextEdit*>();
	}
	if (!edit || !edit->viewport()) {
		return;
	}
	if (edit->viewport()->findChild<ComposeAnimOverlay*>()) {
		return;
	}
	ComposeOverlays.erase(std::remove_if(ComposeOverlays.begin(), ComposeOverlays.end(), [](const auto &p) {
		return p.isNull();
	}), ComposeOverlays.end());
	ComposeOverlays.emplace_back(new ComposeAnimOverlay(edit));
}

void TriggerComposeSendBurst() {
	for (auto &overlay : ComposeOverlays) {
		if (overlay) {
			overlay->triggerBurst();
		}
	}
}

QString DrawOverlayInfo() {
	auto w = OverlayWidth.load();
	auto h = OverlayHeight.load();
	auto dark = OverlayDark.load();
	if (QCoreApplication::instance()
		&& QThread::currentThread() == QCoreApplication::instance()->thread()) {
		if (const auto controller = ActiveController()) {
			if (const auto body = controller->widget()->bodyWidget()) {
				w = body->width();
				h = body->height();
				OverlayWidth.store(w);
				OverlayHeight.store(h);
			}
		}
		dark = Window::Theme::IsNightMode();
		OverlayDark.store(dark);
	}
	if (w <= 0 || h <= 0) {
		EnsureMetrics();
		QMutexLocker lock(&MetricsMutex);
		w = WidthPx > 0 ? WidthPx : 1280;
		h = HeightPx > 0 ? HeightPx : 800;
	}
	return QJsonDocument(QJsonObject{
		{ u"w"_q, w },
		{ u"h"_q, h },
		{ u"dpr"_q, 1.0 },
		{ u"dark"_q, dark },
	}).toJson(QJsonDocument::Compact);
}

double MeasureText(const QString &text, int sizePx, bool bold) {
	auto font = QGuiApplication::font();
	font.setPixelSize(std::max(1, sizePx));
	font.setBold(bold);
	return QFontMetricsF(font).horizontalAdvance(text);
}

QString UiMetrics() {
	EnsureMetrics();
	QJsonObject data;
	{
		QMutexLocker lock(&MetricsMutex);
		data = QJsonObject{
			{ u"dp"_q, DpScale },
			{ u"width"_q, SheetWidth() },
			{ u"height"_q, HeightPx },
		};
	}
	return QJsonDocument(data).toJson(QJsonDocument::Compact);
}

int64 ThemeColor(const QString &name) {
	return ColorByName(name);
}

}
