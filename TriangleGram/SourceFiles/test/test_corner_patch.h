#pragma once

#include "base/basic_types.h"

#include <QtCore/QPoint>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QRegion>

#include <vector>

namespace Test {

class Runner;


inline constexpr auto kCoverageSameKind = 0.03;
inline constexpr auto kCoverageCrossKind = 0.06;

inline constexpr auto kCoverageMinContrast = 24;

enum class PatchCorner {
	TopLeft,
	TopRight,
	BottomLeft,
	BottomRight,
};

[[nodiscard]] QString PatchCornerName(PatchCorner corner);

[[nodiscard]] QPoint CornerMostPixel(QSize size, PatchCorner corner);

struct CornerPatch {
	QImage image;
	PatchCorner corner = PatchCorner::TopLeft;
	QColor media;
};

struct CornerBackground {
	PatchCorner corner = PatchCorner::TopLeft;
	QSize size;
	QPoint at = QPoint(-1, -1);
	QColor color;
	QColor media;
	std::vector<uchar> mask;
	int pixels = 0;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty() && (pixels > 0);
	}

	[[nodiscard]] bool background(QPoint point) const;
};

[[nodiscard]] CornerBackground ReadCornerBackground(const CornerPatch &patch);

[[nodiscard]] QString CornerBackgroundText(const CornerBackground &reading);

struct CornerCoverage {
	QSize size;
	QColor background;
	QColor media;
	int channel = -1;
	int contrast = 0;
	std::vector<double> values;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty() && !values.empty();
	}
};

[[nodiscard]] CornerCoverage ReadCornerCoverage(
	const QImage &image,
	QColor background,
	QColor media);

[[nodiscard]] QString CornerCoverageText(const CornerCoverage &coverage);

struct CornerChrome {
	PatchCorner corner = PatchCorner::TopLeft;
	QSize size;
	QRegion region;
	int pixels = 0;
	int arcPixels = -1;
	int backgroundPixels = -1;
	QString refusal;

	[[nodiscard]] bool accepted() const {
		return refusal.isEmpty()
			&& (pixels > 0)
			&& (arcPixels == 0)
			&& (backgroundPixels == 0);
	}
};

[[nodiscard]] CornerChrome GateCornerChrome(
	const CornerPatch &gate,
	const QRegion &region);

[[nodiscard]] QString CornerChromeText(const CornerChrome &chrome);

struct CornerCoverageCompare {
	PatchCorner corner = PatchCorner::TopLeft;
	double tolerance = 0.;
	double maxDelta = -1.;
	QPoint worst = QPoint(-1, -1);
	double subjectAtWorst = 0.;
	double referenceAtWorst = 0.;
	int over = -1;
	int total = -1;
	int excluded = -1;
	QString subjectCorner;
	QString colors;
	QString refusal;

	[[nodiscard]] bool same() const {
		return refusal.isEmpty() && (total > 0) && (over == 0);
	}
};

[[nodiscard]] CornerCoverageCompare CompareCornerCoverage(
	const CornerPatch &subject,
	const CornerPatch &reference,
	double tolerance,
	const CornerChrome *chrome = nullptr);

[[nodiscard]] QString CornerCoverageCompareText(
	const CornerCoverageCompare &compare);

struct CornerContainment {
	PatchCorner corner = PatchCorner::TopLeft;
	QColor background;
	int mask = -1;
	int widened = -1;
	int excluded = -1;
	int changed = -1;
	int worstDelta = -1;
	QPoint worst = QPoint(-1, -1);
	QStringList first;
	QString refusal;

	[[nodiscard]] bool contained() const {
		return refusal.isEmpty() && (mask > 0) && (changed == 0);
	}
};

[[nodiscard]] CornerContainment ReadCornerContainment(
	const CornerPatch &reference,
	const QImage &subject,
	const QImage &secondReference = QImage(),
	const CornerChrome *chrome = nullptr);

[[nodiscard]] QString CornerContainmentText(const CornerContainment &reading);

void AppendCornerPatchSelfTest(not_null<Runner*> runner);

}
