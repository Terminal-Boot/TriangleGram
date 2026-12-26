#pragma once

#include <QtGui/QImage>

class QJsonObject;
class QObject;
class QWidget;

namespace Ui {
class GenericBox;
}

namespace TgPlugins::Views {

struct MessageMotionState {
	bool active = false;
	double alpha = 1.;
	double scale = 1.;
	double offsetX = 0.;
	double pivotX = 0.;
	double pivotY = 0.;
};

void ShowSheet(const QString &payload);
bool FillBox(not_null<Ui::GenericBox*> box, int64 id, const QJsonObject &rootJson);
void Update(const QString &payload);
void DismissSheet(int64 id);
void ShowOverlay(const QString &payload);
void UpdateOverlay(const QString &payload);
void RemoveOverlay(int64 id);
void RenderCanvas(int64 id, int width, int height, const QString &ops);
void DrawBitmapOps(int64 id, int width, int height, const QString &ops);
void ScaleBitmap(int64 srcId, int64 dstId, int width, int height);
void CopyBitmap(int64 srcId, int64 dstId);
void BlurBitmap(int64 id, int radius);
[[nodiscard]] uint32 GetBitmapPixel(int64 id, int x, int y);
[[nodiscard]] int64 RegisterNativeBitmap(const QImage &image);
void FreeBitmap(int64 id);
void SetDrawOverlay(const QString &ops);
void ClearDrawOverlay();
void TriggerRipple(double x, double y, double intensity);
void SetMediaGlowFrame(int width, int height, const QString &ops);
void ClearMediaGlow();
[[nodiscard]] QImage MediaGlowImage();
void SetMediaGlowRepaint(QObject *guard, Fn<void()> repaint);
[[nodiscard]] MessageMotionState BeginMessageMotion(
	QWidget *owner,
	uint64 historyKey,
	uint64 itemKey,
	bool out,
	bool isGroup,
	bool isRecent,
	int width,
	int top,
	int height);
void ResetMessageMotion(QWidget *owner);
void AttachComposeAnimation(QWidget *fieldWidget);
void TriggerComposeSendBurst();
QString DrawOverlayInfo();
double MeasureText(const QString &text, int sizePx, bool bold);
QString UiMetrics();
int64 ThemeColor(const QString &name);

}
