#pragma once

namespace Test {

[[nodiscard]] QString EvidenceDir();
[[nodiscard]] QString ScreenshotsDir();

void LogRaw(const QString &line);

void Step(const QString &text);
void Pass(const QString &text, const QString &details = QString());
void Fail(const QString &text, const QString &details = QString());

void Skipped(const QString &what, const QString &details = QString());

void Check(bool ok, const QString &what, const QString &details = QString());
void Note(const QString &text);

[[nodiscard]] QString TelemetryNumber(double value, int decimals = 0);

enum class NumberFormat {
	Ordinary,
	Telemetry,
};

void RequestTelemetryNumbers();

[[nodiscard]] NumberFormat HelperNumberFormat();

[[nodiscard]] QString HelperNumber(qint64 value, NumberFormat format);

[[nodiscard]] QString ArgNumber(
	const QString &text,
	qint64 value,
	NumberFormat format);

[[nodiscard]] QString CheckNearText(
	int actual,
	int expected,
	int tolerance,
	const QString &what,
	NumberFormat format);

void CheckNear(
	int actual,
	int expected,
	int tolerance,
	const QString &what);

[[nodiscard]] QString GeometryText(
	const QString &name,
	const QRect &rect,
	NumberFormat format);

void LogGeometry(const QString &name, const QRect &rect);

[[nodiscard]] int FailureCount();
[[nodiscard]] int SkippedCount();

void Complete();
[[nodiscard]] crl::time CompletedAt();

}
