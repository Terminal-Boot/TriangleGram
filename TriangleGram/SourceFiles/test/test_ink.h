#pragma once

#include "base/basic_types.h"

#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <vector>

namespace Test {

class Runner;

inline constexpr auto kInkDelta = 45;
inline constexpr auto kSameTolerance = 40;
inline constexpr auto kOnLine = 10.;
inline constexpr auto kInkMargin = 8.;
inline constexpr auto kBackgroundSame = 6;
inline constexpr auto kMinInkPixels = 24;
inline constexpr auto kChromaticFloor = 24;
inline constexpr auto kChromaticDensityFloor = 0.40;
inline constexpr auto kGlyphCoreTolerance = 8;
inline constexpr auto kGlyphSurroundGap = 2;
inline constexpr auto kGlyphSurroundStrip = 8;
inline constexpr auto kGlyphSurroundSmooth = 6;

struct InkCandidate {
	QString name;
	QColor color;
};

enum class InkScanState {
	NotScanned,
	OutsideImage,
	NoRowsInBand,
	CandidatesCollide,
	NoInk,
	Classified,
	BackgroundCollinear,
};

[[nodiscard]] QString InkScanStateName(InkScanState state);

struct DerivedBand {
	bool ok = false;
	QRect fillRegion;
	QRect band;
	std::vector<int> rows;
	int rowsExamined = 0;
	int fillRows = 0;
	QString reason;
};

struct InkCount {
	int index = -1;
	QString name;
	QColor color;
	int count = -1;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty();
	}
};

struct InkScan {
	bool ok = false;
	QRect band;
	QColor background;
	QColor ink;
	QColor classifiedInk;
	int total = 0;
	int inkPixels = 0;
	int backgroundPixels = 0;
	int ambiguous = 0;
	int scannedRows = 0;
	int widestRun = 0;
	int widestRunRow = -1;
	std::vector<InkCandidate> candidates;
	std::vector<int> counts;
	InkScanState state = InkScanState::NotScanned;
	QString reason;

	[[nodiscard]] InkCount countAt(int index) const;
};

struct InkMeasure {
	DerivedBand derived;
	InkScan scan;
	bool separable = false;
	QString collision;
	float64 contrast = 0.;
	QString report;
};

[[nodiscard]] int ChannelDelta(QColor a, QColor b);

[[nodiscard]] bool Separable(const std::vector<InkCandidate> &candidates);

[[nodiscard]] QString CollisionDump(
	const std::vector<InkCandidate> &candidates);

[[nodiscard]] DerivedBand DeriveBand(
	const QImage &image,
	QRect box,
	QColor fill);

[[nodiscard]] InkScan ScanInk(
	const QImage &image,
	QRect band,
	std::vector<InkCandidate> candidates,
	const std::vector<int> &onlyRows = {});

[[nodiscard]] float64 InkContrast(QColor a, QColor b);

[[nodiscard]] QString FormatInkReport(
	QColor fill,
	QColor ink,
	float64 contrast,
	int inkPixels);

[[nodiscard]] QString InkCountDetails(const InkCount &reading);

[[nodiscard]] QString FormatInkScan(const InkScan &scan, QColor fill);

[[nodiscard]] InkMeasure MeasurePaintedInk(
	const QImage &image,
	QRect box,
	QColor fill,
	std::vector<InkCandidate> candidates);

struct ChromaticBox {
	QRect box;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty();
	}
};

struct ChromaticMean {
	QColor color;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty();
	}
};

struct ChromaticDensity {
	float64 density = 0.;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty();
	}
};

enum class ChromaticRasterState {
	NotScanned,
	OutsideBand,
	NoChromatic,
	BelowDensity,
	Found,
};

[[nodiscard]] QString ChromaticRasterStateName(ChromaticRasterState state);

struct ChromaticRaster {
	bool ok = false;
	QRect band;
	int totalChromatic = 0;
	QRect box;
	int matched = 0;
	float64 density = 0.;
	QColor mean;
	ChromaticRasterState state = ChromaticRasterState::NotScanned;
	QString reason;

	[[nodiscard]] bool found() const {
		return state == ChromaticRasterState::Found;
	}
	[[nodiscard]] ChromaticBox readBox() const;
	[[nodiscard]] ChromaticMean readMean() const;
	[[nodiscard]] ChromaticDensity readDensity() const;
};

[[nodiscard]] ChromaticRaster ReadChromaticRaster(
	const QImage &image,
	QRect band,
	QColor pen,
	QColor fill);

[[nodiscard]] QString FormatChromaticRaster(const ChromaticRaster &reading);

enum class GlyphBackground {
	BandMode,
	Surround,
};

[[nodiscard]] QString GlyphBackgroundName(GlyphBackground source);

enum class GlyphCoreState {
	Unread,
	OutsideBand,
	NoPaint,
	NoSolidCore,
	NoBackground,
	Measured,
};

[[nodiscard]] QString GlyphCoreStateName(GlyphCoreState state);

struct GlyphCoreModal {
	QColor color;
	int count = -1;
	int cores = -1;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty();
	}
};

struct GlyphCoreSolid {
	int index = -1;
	int count = -1;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty();
	}
};

struct GlyphCore {
	bool ok = false;
	QRect band;
	GlyphBackground source = GlyphBackground::BandMode;
	QColor background;
	int backgroundSpread = -1;
	int total = 0;
	int inkPixels = 0;
	int cores = 0;
	int strongest = -1;
	QColor modal;
	int modalCount = -1;
	std::vector<InkCandidate> pens;
	std::vector<int> solid;
	GlyphCoreState state = GlyphCoreState::Unread;
	QString reason;

	[[nodiscard]] GlyphCoreModal readModal() const;
	[[nodiscard]] GlyphCoreSolid solidAt(int index) const;
};

[[nodiscard]] GlyphCore ReadGlyphCore(
	const QImage &image,
	QRect band,
	std::vector<InkCandidate> pens = {},
	GlyphBackground source = GlyphBackground::BandMode);

[[nodiscard]] QString FormatGlyphCore(const GlyphCore &reading);

inline constexpr auto kIsolatedGlyphCoverage = 0.5;

enum class IsolatedGlyphState {
	Unread,
	BandOutsideImage,
	NoInk,
	NoPen,
	Clipped,
	Ambiguous,
	Isolated,
};

[[nodiscard]] QString IsolatedGlyphStateName(IsolatedGlyphState state);

struct IsolatedGlyphBox {
	QRect bounds;
	QString refusal;

	[[nodiscard]] bool read() const {
		return refusal.isEmpty();
	}
};

struct IsolatedGlyphComponent {
	QRect bounds;
	int pixels = 0;
	bool interior = false;
};

struct IsolatedGlyph {
	bool ok = false;
	QRect band;
	QColor background;
	QColor pen;
	int inkPixels = -1;
	int interior = 0;
	QRect bounds;
	std::vector<IsolatedGlyphComponent> components;
	IsolatedGlyphState state = IsolatedGlyphState::Unread;
	QString reason;

	[[nodiscard]] IsolatedGlyphBox readBounds() const;
};

[[nodiscard]] IsolatedGlyph ReadIsolatedGlyph(const QImage &image, QRect band);

[[nodiscard]] QString FormatIsolatedGlyph(const IsolatedGlyph &reading);

void AppendDeriveBandSelfTest(not_null<Runner*> runner);

}
