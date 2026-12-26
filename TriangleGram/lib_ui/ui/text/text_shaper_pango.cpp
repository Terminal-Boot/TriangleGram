#include "ui/text/text_shaper.h"

#include "ui/text/text_block.h"
#include "ui/style/style_core.h"
#include "styles/style_basic.h"
#include "ui/integration.h"
#include "base/debug_log.h"

#include <pango/pangocairo.h>

#if __has_include(<pango/pangofc-font.h>)
#include <pango/pangofc-font.h>
#define LIB_UI_PANGO_OVER_FONTCONFIG

#include "ui/platform/linux/ui_font_settings_linux.h"
#endif

#if !PANGO_VERSION_CHECK(1, 56, 0) && __has_include(<dlfcn.h>)
#include <dlfcn.h>
#endif

#include <QtCore/QtMath>
#include <QtCore/QDir>
#include <QtCore/QTextBoundaryFinder>
#include <QtCore/QThread>
#include <QtGui/QPainter>
#include <QtGui/QPaintEngine>
#include <QtGui/QBackingStore>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#include <atomic>
#include <mutex>
#include <new>
#include <optional>

namespace Ui::Text {
namespace {

[[nodiscard]] Fixed FromPango(int units, qreal ratio) {
	const auto raw = units / ((PANGO_SCALE / 64) * ratio);
	return Fixed::FromRaw(int(base::SafeRound(raw)));
}

[[nodiscard]] int ToPango(Fixed value, qreal ratio) {
	return int(base::SafeRound(value.raw() * (PANGO_SCALE / 64) * ratio));
}

}

namespace {

class Text final {
public:
	explicit Text(QStringView text);

	[[nodiscard]] const char *data() const {
		return _utf8.constData();
	}
	[[nodiscard]] int size() const {
		return int(_utf8.size());
	}

	[[nodiscard]] int toUtf8(int position) const {
		return _toUtf8[position];
	}
	[[nodiscard]] int toUtf16(int byte) const {
		return _toUtf16[byte];
	}
	[[nodiscard]] const QString &utf16() const {
		return _utf16;
	}

private:
	[[nodiscard]] bool fill(QStringView text);

	QString _utf16;
	QByteArray _utf8;

	std::vector<int> _toUtf8;
	std::vector<int> _toUtf16;

};

Text::Text(QStringView text) {
	_utf16 = text.toString();
	_utf8 = text.toUtf8();
	if (fill(text)) {
		return;
	}

	for (auto i = 0, count = int(_utf16.size()); i != count; ++i) {
		const auto ch = _utf16.at(i);
		if (ch.isHighSurrogate()
			&& i + 1 < count
			&& _utf16.at(i + 1).isLowSurrogate()) {
			++i;
		} else if (ch.isSurrogate()) {
			_utf16[i] = QChar::ReplacementCharacter;
		}
	}
	_utf8 = _utf16.toUtf8();
	const auto filled = fill(_utf16);
	Ensures(filled);
}

bool Text::fill(QStringView text) {
	_toUtf8.resize(text.size() + 1);
	_toUtf16.resize(_utf8.size() + 1);

	auto byte = 0;
	for (auto i = 0, count = int(text.size()); i != count; ++i) {
		const auto ch = text.at(i);
		if (ch.isLowSurrogate()) {
			if (!i || !text.at(i - 1).isHighSurrogate()) {
				return false;
			}
			_toUtf8[i] = _toUtf8[i - 1];
			continue;
		} else if (ch.isHighSurrogate()
			&& (i + 1 == count || !text.at(i + 1).isLowSurrogate())) {
			return false;
		}
		_toUtf8[i] = byte;
		const auto length = ch.isHighSurrogate()
			? 4
			: (ch.unicode() < 0x80)
			? 1
			: (ch.unicode() < 0x800)
			? 2
			: 3;
		for (auto j = 0; j != length; ++j) {
			_toUtf16[byte + j] = i;
		}
		byte += length;
	}
	_toUtf8[text.size()] = byte;
	_toUtf16[_utf8.size()] = int(text.size());
	return true;
}

[[nodiscard]] PangoFontDescription *FontDescription(
		const QFont &font,
		qreal ratio) {
	const auto result = pango_font_description_new();

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	const auto resolved = font.resolveMask();
#else
	const auto resolved = font.resolve();
#endif


	auto families = QStringList();

	for (const auto &family : font.families()) {
		if (family.isEmpty()) {
			continue;
		}
		families.push_back(family);
		for (const auto &substitute : QFont::substitutes(family)) {
			if (!substitute.isEmpty()) {
				families.push_back(substitute);
			}
		}
	}

	if (!families.isEmpty()) {
		pango_font_description_set_family(
			result,
			families.join(',').toUtf8().constData());
	}
	if (!(resolved & QFont::SizeResolved)) {
	} else if (font.pixelSize() > 0) {
		pango_font_description_set_absolute_size(
			result,
			font.pixelSize() * double(PANGO_SCALE) * ratio);
	} else {
		pango_font_description_set_size(
			result,
			int(base::SafeRound(font.pointSizeF() * PANGO_SCALE * ratio)));
	}
	if (resolved & QFont::WeightResolved) {
		pango_font_description_set_weight(
			result,
			PangoWeight(font.weight()));
	}
	if (resolved & QFont::StyleResolved) {
		pango_font_description_set_style(
			result,
			(font.style() == QFont::StyleOblique)
			? PANGO_STYLE_OBLIQUE
			: font.italic()
			? PANGO_STYLE_ITALIC
			: PANGO_STYLE_NORMAL);
	}

	return result;
}



void ReorderVisually(
		gsl::span<const Item> items,
		gsl::span<int> order) {
	const auto count = int(items.size());
	auto highest = uchar(0);
	auto lowestOdd = uchar(63);
	for (auto i = 0; i != count; ++i) {
		order[i] = i;
		const auto level = items[i].bidiLevel;
		highest = std::max(highest, level);
		if (level % 2) {
			lowestOdd = std::min(lowestOdd, level);
		}
	}
	for (auto level = highest; level >= lowestOdd && level > 0; --level) {
		for (auto i = 0; i != count; ++i) {
			if (items[order[i]].bidiLevel < level) {
				continue;
			}
			auto till = i;
			while (till + 1 != count
				&& items[order[till + 1]].bidiLevel >= level) {
				++till;
			}
			std::reverse(begin(order) + i, begin(order) + till + 1);
			i = till;
		}
	}
}

[[nodiscard]] cairo_font_options_t *MakeSystemFontOptions() {
	const auto make = []() -> cairo_font_options_t* {
#ifdef LIB_UI_PANGO_OVER_FONTCONFIG
		const auto settings = Platform::FontSettings();
		if (!settings.antialias && !settings.hinting) {
			return nullptr;
		}
		const auto options = cairo_font_options_create();
		if (const auto antialias = settings.antialias) {
			cairo_font_options_set_antialias(options, [&] {
				switch (*antialias) {
				case Platform::FontAntialias::None:
					return CAIRO_ANTIALIAS_NONE;
				case Platform::FontAntialias::Subpixel:
					return CAIRO_ANTIALIAS_SUBPIXEL;
				}
				return CAIRO_ANTIALIAS_GRAY;
			}());

			if (*antialias == Platform::FontAntialias::Subpixel) {
				if (const auto order = settings.subpixelOrder) {
					cairo_font_options_set_subpixel_order(options, [&] {
						switch (*order) {
						case Platform::FontSubpixelOrder::Bgr:
							return CAIRO_SUBPIXEL_ORDER_BGR;
						case Platform::FontSubpixelOrder::Vrgb:
							return CAIRO_SUBPIXEL_ORDER_VRGB;
						case Platform::FontSubpixelOrder::Vbgr:
							return CAIRO_SUBPIXEL_ORDER_VBGR;
						}
						return CAIRO_SUBPIXEL_ORDER_RGB;
					}());
				}
			}
		}
		if (const auto hinting = settings.hinting) {
			cairo_font_options_set_hint_style(options, [&] {
				switch (*hinting) {
				case Platform::FontHinting::None:
					return CAIRO_HINT_STYLE_NONE;
				case Platform::FontHinting::Slight:
					return CAIRO_HINT_STYLE_SLIGHT;
				case Platform::FontHinting::Medium:
					return CAIRO_HINT_STYLE_MEDIUM;
				}
				return CAIRO_HINT_STYLE_FULL;
			}());
		}
		return options;
#else
		return nullptr;
#endif
	};
	return make();
}

struct PublishedFontOptions {
	std::mutex mutex;
	cairo_font_options_t *options = nullptr;
	std::atomic<int> generation = 0;
};

[[nodiscard]] PublishedFontOptions &SystemFontOptions() {
	static auto result = PublishedFontOptions();
	return result;
}

void PublishSystemFontOptions() {
	const auto options = MakeSystemFontOptions();
	auto &published = SystemFontOptions();
	auto lock = std::unique_lock(published.mutex);
	if (published.options) {
		cairo_font_options_destroy(published.options);
	}
	published.options = options;
	++published.generation;
}

void ApplySystemFontOptions(PangoContext *context, int &applied) {
	auto &published = SystemFontOptions();
	if (published.generation.load() == applied) {
		return;
	}
	auto lock = std::unique_lock(published.mutex);
	pango_cairo_context_set_font_options(context, published.options);
	applied = published.generation.load();
}

void NotifyFontOptionsChanged() {
	auto event = QEvent(QEvent::FontChange);
	for (const auto widget : QApplication::allWidgets()) {
		QCoreApplication::sendEvent(widget, &event);
	}
}

void WatchSystemFontOptions() {
	static auto lifetime = std::optional<rpl::lifetime>();
	if (lifetime) {
		return;
	}
	lifetime.emplace();
	PublishSystemFontOptions();
#ifdef LIB_UI_PANGO_OVER_FONTCONFIG
	Platform::FontSettingsChanges(
	) | rpl::on_next([] {
		PublishSystemFontOptions();
		NotifyFontOptionsChanged();
	}, *lifetime);
#endif
}

[[nodiscard]] bool OnMainThread() {
	const auto application = QCoreApplication::instance();
	return application
		&& (QThread::currentThread() == application->thread());
}

struct Ring;

struct PerThread {
	~PerThread();

	PangoFontMap *fontMap = nullptr;
	PangoContext *context = nullptr;
	int applied = 0;
	std::unique_ptr<Ring> ring;
};

[[nodiscard]] PerThread &ThisThread() {
	thread_local auto result = PerThread();
	return result;
}

std::vector<QString> ExtractedFonts;

using FontFileAdder = gboolean(*)(PangoFontMap*, const char*, GError**);

[[nodiscard]] FontFileAdder ResolveFontFileAdder() {
#if PANGO_VERSION_CHECK(1, 56, 0)
	return pango_font_map_add_font_file;
#elif __has_include(<dlfcn.h>)
	static const auto result = reinterpret_cast<FontFileAdder>(
		dlsym(RTLD_DEFAULT, "pango_font_map_add_font_file"));
	return result;
#else
	return nullptr;
#endif
}

void AddApplicationFonts(not_null<PangoFontMap*> map) {
	const auto add = ResolveFontFileAdder();
	if (!add) {
		return;
	}
	for (const auto &path : ExtractedFonts) {
		GError *error = nullptr;
		if (!add(map, path.toUtf8().constData(), &error)) {
			LOG(("Font Error: Pango could not add '%1': %2.").arg(
				path,
				QString::fromUtf8(error->message)));
			g_error_free(error);
		}
	}
}

[[nodiscard]] PangoFontMap *FontMap() {
	auto &local = ThisThread();
	if (!local.fontMap) {
		local.fontMap = pango_cairo_font_map_new();
		AddApplicationFonts(local.fontMap);
	}
	return local.fontMap;
}

[[nodiscard]] PangoContext *Context() {
	auto &local = ThisThread();
	if (!local.context) {
		local.context = pango_font_map_create_context(FontMap());
		if (OnMainThread()) {
			WatchSystemFontOptions();
		}
	}
	ApplySystemFontOptions(local.context, local.applied);
	return local.context;
}

#ifdef LIB_UI_PANGO_OVER_FONTCONFIG
[[nodiscard]] FcPattern *FontPattern(PangoFont *font) {
	if (!PANGO_IS_FC_FONT(font)) {
		return nullptr;
	}
	const auto fc = PANGO_FC_FONT(font);
#if PANGO_VERSION_CHECK(1, 48, 0)
	return pango_fc_font_get_pattern(fc);
#elif __has_include(<dlfcn.h>)
	using Getter = FcPattern*(*)(PangoFcFont*);
	static const auto getter = reinterpret_cast<Getter>(
		dlsym(RTLD_DEFAULT, "pango_fc_font_get_pattern"));
	return getter ? getter(fc) : nullptr;
#else
	return nullptr;
#endif
}
#endif

[[nodiscard]] bool SupportsSubpixelPositions(PangoFont *font) {
#ifdef LIB_UI_PANGO_OVER_FONTCONFIG
	const auto pattern = FontPattern(font);
	const auto scaled = PANGO_IS_CAIRO_FONT(font)
		? pango_cairo_font_get_scaled_font(PANGO_CAIRO_FONT(font))
		: nullptr;
	const auto options = cairo_font_options_create();
	const auto guard = gsl::finally([&] {
		cairo_font_options_destroy(options);
	});
	if (scaled && cairo_scaled_font_status(scaled) == CAIRO_STATUS_SUCCESS) {
		cairo_scaled_font_get_font_options(scaled, options);
	}
	auto antialias = FcTrue;
	if ((pattern
			&& FcPatternGetBool(pattern, FC_ANTIALIAS, 0, &antialias)
				== FcResultMatch
			&& !antialias)
		|| (cairo_font_options_get_antialias(options)
			== CAIRO_ANTIALIAS_NONE)) {
		return false;
	}
	auto hinting = FcTrue;
	auto style = FC_HINT_FULL;
	if (pattern
		&& FcPatternGetInteger(pattern, FC_HINT_STYLE, 0, &style)
			!= FcResultMatch) {
		style = FC_HINT_FULL;
	}
	if ((style == FC_HINT_NONE)
		|| (pattern
			&& FcPatternGetBool(pattern, FC_HINTING, 0, &hinting)
				== FcResultMatch
			&& !hinting)) {
		return true;
	}
	switch (cairo_font_options_get_hint_style(options)) {
	case CAIRO_HINT_STYLE_NONE:
	case CAIRO_HINT_STYLE_SLIGHT:
		return true;
	case CAIRO_HINT_STYLE_MEDIUM:
	case CAIRO_HINT_STYLE_FULL:
		return false;
	case CAIRO_HINT_STYLE_DEFAULT:
		break;
	}
	return (style == FC_HINT_SLIGHT);
#else
	return false;
#endif
}

struct FittingWidths {
	cairo_scaled_font_t *designed = nullptr;
	base::flat_map<PangoGlyph, double> added;
};

[[nodiscard]] FittingWidths *FittingWidthsOf(cairo_scaled_font_t *fitted) {
	static const auto key = cairo_user_data_key_t();
	const auto already = cairo_scaled_font_get_user_data(fitted, &key);
	if (already) {
		return static_cast<FittingWidths*>(already);
	}
	auto matrix = cairo_matrix_t();
	auto ctm = cairo_matrix_t();
	cairo_scaled_font_get_font_matrix(fitted, &matrix);
	cairo_scaled_font_get_ctm(fitted, &ctm);
	const auto options = cairo_font_options_create();
	const auto guard = gsl::finally([&] {
		cairo_font_options_destroy(options);
	});
	cairo_scaled_font_get_font_options(fitted, options);
	cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
	const auto designed = cairo_scaled_font_create(
		cairo_scaled_font_get_font_face(fitted),
		&matrix,
		&ctm,
		options);
	if (cairo_scaled_font_status(designed) != CAIRO_STATUS_SUCCESS) {
		cairo_scaled_font_destroy(designed);
		return nullptr;
	}
	const auto result = new FittingWidths{ .designed = designed };
	const auto destroy = [](void *data) {
		const auto widths = static_cast<FittingWidths*>(data);
		cairo_scaled_font_destroy(widths->designed);
		delete widths;
	};
	if (cairo_scaled_font_set_user_data(fitted, &key, result, destroy)
		!= CAIRO_STATUS_SUCCESS) {
		destroy(result);
		return nullptr;
	}
	return result;
}

[[nodiscard]] bool FitAdvancesToHinting(
		const PangoAnalysis *analysis,
		PangoGlyphString *glyphs) {
	const auto font = analysis->font;
	if (!PANGO_IS_CAIRO_FONT(font)) {
		return false;
	}
	const auto fitted = pango_cairo_font_get_scaled_font(
		PANGO_CAIRO_FONT(font));
	if (!fitted || cairo_scaled_font_status(fitted) != CAIRO_STATUS_SUCCESS) {
		return false;
	}
	static auto mutex = std::mutex();
	auto lock = std::unique_lock(mutex);
	const auto widths = FittingWidthsOf(fitted);
	if (!widths) {
		return false;
	}
	for (auto i = 0; i != glyphs->num_glyphs; ++i) {
		auto &geometry = glyphs->glyphs[i].geometry;
		const auto index = glyphs->glyphs[i].glyph;
		auto j = widths->added.find(index);
		if (j == end(widths->added)) {
			const auto glyph = cairo_glyph_t{ .index = index };
			auto fittedExtents = cairo_text_extents_t();
			auto designedExtents = cairo_text_extents_t();
			cairo_scaled_font_glyph_extents(fitted, &glyph, 1, &fittedExtents);
			cairo_scaled_font_glyph_extents(
				widths->designed,
				&glyph,
				1,
				&designedExtents);
			j = widths->added.emplace(
				index,
				fittedExtents.x_advance - designedExtents.x_advance).first;
		}
		const auto shaped = geometry.width / double(PANGO_SCALE);
		const auto width = shaped + j->second;
		geometry.width = int(std::round(width)) * PANGO_SCALE;
		geometry.x_offset = PANGO_UNITS_ROUND(geometry.x_offset);
		geometry.y_offset = PANGO_UNITS_ROUND(geometry.y_offset);
	}
	return true;
}

void ShapeItem(
		const char *itemText,
		int itemLength,
		const char *paragraphText,
		int paragraphLength,
		const PangoAnalysis *analysis,
		PangoGlyphString *glyphs,
		bool rounds) {
#if PANGO_VERSION_CHECK(1, 44, 0)
	pango_shape_with_flags(
		itemText,
		itemLength,
		paragraphText,
		paragraphLength,
		analysis,
		glyphs,
		rounds ? PANGO_SHAPE_ROUND_POSITIONS : PANGO_SHAPE_NONE);
#else
#if __has_include(<dlfcn.h>)
	using Shaper = void(*)(
		const char*,
		int,
		const char*,
		int,
		const PangoAnalysis*,
		PangoGlyphString*,
		int);
	static const auto shaper = reinterpret_cast<Shaper>(
		dlsym(RTLD_DEFAULT, "pango_shape_with_flags"));
	if (shaper) {
		shaper(
			itemText,
			itemLength,
			paragraphText,
			paragraphLength,
			analysis,
			glyphs,
			rounds ? 1 : 0);
		return;
	}
#endif
	pango_shape_full(
		itemText,
		itemLength,
		paragraphText,
		paragraphLength,
		analysis,
		glyphs);
#endif
}

void RoundVerticalOffsets(PangoGlyphString *glyphs) {
	for (auto i = 0; i != glyphs->num_glyphs; ++i) {
		auto &geometry = glyphs->glyphs[i].geometry;
		geometry.y_offset = PANGO_UNITS_ROUND(geometry.y_offset);
	}
}

void Shape(
		const char *itemText,
		int itemLength,
		const char *paragraphText,
		int paragraphLength,
		const PangoAnalysis *analysis,
		PangoGlyphString *glyphs) {
	const auto fits = !SupportsSubpixelPositions(analysis->font);
	const auto rounds = !fits
		&& (cairo_version() < CAIRO_VERSION_ENCODE(1, 17, 4));
	ShapeItem(
		itemText,
		itemLength,
		paragraphText,
		paragraphLength,
		analysis,
		glyphs,
		rounds);

	if (!fits || pango_version() < PANGO_VERSION_ENCODE(1, 44, 0)) {
		RoundVerticalOffsets(glyphs);
		return;
	} else if (!FitAdvancesToHinting(analysis, glyphs)) {
		ShapeItem(
			itemText,
			itemLength,
			paragraphText,
			paragraphLength,
			analysis,
			glyphs,
			true);
		RoundVerticalOffsets(glyphs);
	}
}

[[nodiscard]] std::optional<unsigned long> EmptyGlyphOf(
		cairo_scaled_font_t *font) {
	using Found = std::optional<unsigned long>;
	static const auto key = cairo_user_data_key_t();
	static auto mutex = std::mutex();
	auto lock = std::unique_lock(mutex);
	if (const auto already = cairo_scaled_font_get_user_data(font, &key)) {
		return *static_cast<Found*>(already);
	}
	auto result = Found();
	auto glyphs = (cairo_glyph_t*)nullptr;
	auto count = 0;
	const auto status = cairo_scaled_font_text_to_glyphs(
		font,
		0.,
		0.,
		" ",
		1,
		&glyphs,
		&count,
		nullptr,
		nullptr,
		nullptr);
	if (status == CAIRO_STATUS_SUCCESS && count == 1) {
		auto extents = cairo_text_extents_t();
		cairo_scaled_font_glyph_extents(font, glyphs, 1, &extents);
		if (!extents.width && !extents.height) {
			result = glyphs[0].index;
		}
	}
	cairo_glyph_free(glyphs);
	const auto stored = new Found(result);
	const auto destroy = [](void *data) {
		delete static_cast<Found*>(data);
	};
	if (cairo_scaled_font_set_user_data(font, &key, stored, destroy)
		!= CAIRO_STATUS_SUCCESS) {
		destroy(stored);
	}
	return result;
}

void PadRun(
		cairo_t *context,
		unsigned long empty,
		QRectF ink,
		QVarLengthArray<cairo_glyph_t, 64> &list) {
	if (ink.isEmpty()) {
		return;
	}
	auto left = std::numeric_limits<double>::max();
	auto top = left;
	auto right = std::numeric_limits<double>::lowest();
	auto bottom = right;
	for (auto [cornerX, cornerY] : {
			std::pair(ink.left(), ink.top()),
			std::pair(ink.right(), ink.top()),
			std::pair(ink.left(), ink.bottom()),
			std::pair(ink.right(), ink.bottom()),
		}) {
		cairo_user_to_device(context, &cornerX, &cornerY);
		left = std::min(left, cornerX);
		top = std::min(top, cornerY);
		right = std::max(right, cornerX);
		bottom = std::max(bottom, cornerY);
	}
	constexpr auto kOutside = 2.;
	for (auto [cornerX, cornerY] : {
			std::pair(left - kOutside, top - kOutside),
			std::pair(right + kOutside, top - kOutside),
			std::pair(left - kOutside, bottom + kOutside),
			std::pair(right + kOutside, bottom + kOutside),
		}) {
		cairo_device_to_user(context, &cornerX, &cornerY);
		list.push_back({ .index = empty, .x = cornerX, .y = cornerY });
	}
}

void ShowGlyphs(
		cairo_t *context,
		PangoFont *font,
		PangoGlyphString *glyphs,
		const PangoRectangle &ink,
		bool subpixelAllowed) {
	auto turn = cairo_matrix_t();
	cairo_get_matrix(context, &turn);
	turn.x0 = turn.y0 = 0.;
	const auto turned = (turn.xx != 1.)
		|| (turn.yy != 1.)
		|| (turn.xy != 0.)
		|| (turn.yx != 0.);
	const auto scaled = PANGO_IS_CAIRO_FONT(font)
		? pango_cairo_font_get_scaled_font(PANGO_CAIRO_FONT(font))
		: nullptr;
	if (!scaled) {
		pango_cairo_show_glyph_string(context, font, glyphs);
		return;
	}
	auto matrix = cairo_matrix_t();
	auto ctm = cairo_matrix_t();
	cairo_scaled_font_get_font_matrix(scaled, &matrix);
	cairo_scaled_font_get_ctm(scaled, &ctm);
	cairo_matrix_multiply(&ctm, &ctm, &turn);

	const auto options = cairo_font_options_create();
	const auto guardOptions = gsl::finally([&] {
		cairo_font_options_destroy(options);
	});
	cairo_scaled_font_get_font_options(scaled, options);

	if (!subpixelAllowed
		&& (cairo_font_options_get_antialias(options)
			!= CAIRO_ANTIALIAS_NONE)) {
		cairo_font_options_set_antialias(options, CAIRO_ANTIALIAS_GRAY);
		cairo_font_options_set_subpixel_order(
			options,
			CAIRO_SUBPIXEL_ORDER_DEFAULT);
	}
	const auto with = (subpixelAllowed && !turned)
		? cairo_scaled_font_reference(scaled)
		: cairo_scaled_font_create(
			cairo_scaled_font_get_font_face(scaled),
			&matrix,
			&ctm,
			options);
	const auto guard = gsl::finally([&] {
		cairo_scaled_font_destroy(with);
	});
	if (cairo_scaled_font_status(with) != CAIRO_STATUS_SUCCESS) {
		pango_cairo_show_glyph_string(context, font, glyphs);
		return;
	}

	struct Missing {
		PangoGlyphInfo glyph = {};
		double x = 0.;
		double y = 0.;
	};
	auto x = 0.;
	auto y = 0.;
	cairo_get_current_point(context, &x, &y);
	auto inked = QRectF(
		x + ink.x / double(PANGO_SCALE),
		y + ink.y / double(PANGO_SCALE),
		ink.width / double(PANGO_SCALE),
		ink.height / double(PANGO_SCALE));
	auto list = QVarLengthArray<cairo_glyph_t, 64>();
	auto missing = QVarLengthArray<Missing, 4>();
	for (auto i = 0; i != glyphs->num_glyphs; ++i) {
		const auto &glyph = glyphs->glyphs[i];
		const auto atX = x + (glyph.geometry.x_offset / double(PANGO_SCALE));
		const auto atY = y + (glyph.geometry.y_offset / double(PANGO_SCALE));
		if (glyph.glyph & PANGO_GLYPH_UNKNOWN_FLAG) {
			missing.push_back({ glyph, atX, atY });
		} else if (glyph.glyph != PANGO_GLYPH_EMPTY) {
			list.push_back({
				.index = glyph.glyph,
				.x = atX,
				.y = atY,
			});
		}
		x += glyph.geometry.width / double(PANGO_SCALE);
	}
	if (const auto empty = EmptyGlyphOf(scaled)) {
		if (turned && !list.isEmpty()) {
			auto extents = cairo_text_extents_t();
			cairo_scaled_font_glyph_extents(
				with,
				list.data(),
				list.size(),
				&extents);
			inked = QRectF(
				list.front().x + extents.x_bearing,
				list.front().y + extents.y_bearing,
				extents.width,
				extents.height);
		}
		PadRun(context, *empty, inked, list);
	}
	cairo_set_scaled_font(context, with);
	cairo_show_glyphs(context, list.data(), list.size());

	for (auto &one : missing) {
		auto cluster = 0;
		auto glyph = one.glyph;
		glyph.geometry.x_offset = 0;
		glyph.geometry.y_offset = 0;
		auto single = PangoGlyphString{
			.num_glyphs = 1,
			.glyphs = &glyph,
			.log_clusters = &cluster,
		};
		cairo_move_to(context, one.x, one.y);
		pango_cairo_show_glyph_string(context, font, &single);
	}
}

using Lines = QVarLengthArray<QRect, 2>;

void FillLines(cairo_t *context, QPointF from, const Lines &lines) {
	if (lines.isEmpty()) {
		return;
	}
	for (const auto &line : lines) {
		cairo_rectangle(
			context,
			from.x() + line.x() / double(PANGO_SCALE),
			from.y() + line.y() / double(PANGO_SCALE),
			line.width() / double(PANGO_SCALE),
			line.height() / double(PANGO_SCALE));
	}
	cairo_fill(context);
}

[[nodiscard]] bool drawInPlace(
		QPainter &p,
		QPointF at,
		PangoFont *font,
		PangoGlyphString *glyphs,
		const PangoRectangle &ink,
		const Lines &lines) {
	const auto engine = p.paintEngine();
	if (!engine) {
		return false;
	}
	const auto device = engine->paintDevice();
	if (device->devType() != QInternal::Image) {
		return false;
	}

	const auto image = static_cast<QImage*>(device);
	const auto format = image->format();
	if (format != QImage::Format_ARGB32_Premultiplied
		&& format != QImage::Format_RGB32) {
		return false;
	} else if (p.compositionMode() != QPainter::CompositionMode_SourceOver) {
		return false;
	}

	const auto transform = p.deviceTransform();
	const auto ratio = image->devicePixelRatio();
	if (transform.type() >= QTransform::TxProject) {
		return false;
	}

	const auto surface = cairo_image_surface_create_for_data(
		image->bits(),
		(format == QImage::Format_RGB32) ? CAIRO_FORMAT_RGB24 : CAIRO_FORMAT_ARGB32,
		image->width(),
		image->height(),
		int(image->bytesPerLine()));
	const auto context = cairo_create(surface);
	const auto guard = gsl::finally([&] {
		cairo_destroy(context);
		cairo_surface_destroy(surface);
	});

	auto clip = QRegion();
	auto clipping = false;
	const auto system = engine->systemClip();
	if (!system.isEmpty()) {
		clip = system;
		clipping = true;
	}
	if (p.hasClipping()) {
		const auto user = transform.map(p.clipRegion());
		clip = clipping ? (clip & user) : user;
		clipping = true;
	}
	if (clipping) {
		if (clip.isEmpty()) {
			return true;
		}
		for (const auto &rect : clip) {
			cairo_rectangle(
				context,
				rect.x(),
				rect.y(),
				rect.width(),
				rect.height());
		}
		cairo_clip(context);
	}

	const auto rest = QTransform::fromScale(1. / ratio, 1. / ratio) * transform;
	const auto turn = cairo_matrix_t{
		.xx = rest.m11(),
		.yx = rest.m12(),
		.xy = rest.m21(),
		.yy = rest.m22(),
		.x0 = rest.dx(),
		.y0 = rest.dy(),
	};
	cairo_set_matrix(context, &turn);

	auto position = at * ratio;
	if (rest.type() <= QTransform::TxTranslate) {
		position.setY(std::round(position.y() + turn.y0) - turn.y0);
		if (!SupportsSubpixelPositions(font)) {
			position.setX(std::round(position.x() + turn.x0) - turn.x0);
		}
	}

	const auto widget = (p.device()->devType() == QInternal::Widget)
		? static_cast<QWidget*>(p.device())
		: nullptr;
	const auto window = widget ? widget->window()->windowHandle() : nullptr;
	const auto store = (window && window->isExposed())
		? widget->window()->backingStore()
		: nullptr;
	const auto onScreen = store && (store->paintDevice() == device);
	const auto color = p.pen().color();
	cairo_set_source_rgba(
		context,
		color.redF(),
		color.greenF(),
		color.blueF(),
		color.alphaF() * p.opacity());

	cairo_move_to(context, position.x(), position.y());
	ShowGlyphs(context, font, glyphs, ink, onScreen);
	FillLines(context, position, lines);

	return true;
}

struct Itemized {
	Text text;
	int position = 0;

	GList *items = nullptr;

	std::vector<PangoItem*> list;

	qreal ratio = 1.;

	int length = 0;

	std::vector<uchar> levels;

	int borrowers = 0;

	~Itemized() {
		if (items) {
			g_list_free_full(items, [](gpointer item) {
				pango_item_free(static_cast<PangoItem*>(item));
			});
		}
	}
};

}

struct Paragraph::State {
	void point(Itemized *to) {
		if (itemized == to) {
			return;
		} else if (itemized) {
			--itemized->borrowers;
		}
		itemized = to;
		elideAt = -1;
		if (itemized) {
			++itemized->borrowers;
		}
	}
	~State() {
		point(nullptr);
	}

	Itemized *itemized = nullptr;

	int elideAt = -1;
};

Paragraph::Paragraph() {
	static_assert(sizeof(State) <= sizeof(_storage));
	static_assert(alignof(State) <= alignof(std::max_align_t));
	new (_storage) State;
}

Paragraph::~Paragraph() {
	state().~State();
}

Paragraph::State &Paragraph::state() {
	return *std::launder(reinterpret_cast<State*>(_storage));
}

const Paragraph::State &Paragraph::state() const {
	return *std::launder(reinterpret_cast<const State*>(_storage));
}

void Paragraph::clear() {
	state().point(nullptr);
}

bool Paragraph::ready() const {
	return state().itemized != nullptr;
}

namespace {

struct ResolvedKey {
	uint layoutId = 0;
	int position = 0;
	int length = 0;

	int ratio = 0;

	int blockIndexHint = 0;
	int blockIndexLimit = 0;
	bool baseRtl = false;

	friend bool operator==(const ResolvedKey &, const ResolvedKey &)
		= default;
};

[[nodiscard]] int RatioKey(qreal ratio) {
	return int(base::SafeRound(ratio * 65536.));
}

constexpr auto kKeptParagraphs = 4;

struct Resolved {
	ResolvedKey key;
	std::unique_ptr<Itemized> itemized;
};

struct Ring {
	std::vector<Resolved> kept = std::vector<Resolved>(kKeptParagraphs);
	int next = 0;
};

PerThread::~PerThread() {
	ring = nullptr;
	if (context) {
		g_object_unref(context);
	}
	if (fontMap) {
		g_object_unref(fontMap);
	}
}

[[nodiscard]] Ring &KeptRing() {
	auto &local = ThisThread();
	if (!local.ring) {
		local.ring = std::make_unique<Ring>();
	}
	return *local.ring;
}

[[nodiscard]] Itemized *KeptFor(const ResolvedKey &key) {
	for (const auto &entry : KeptRing().kept) {
		if (entry.itemized && entry.key == key) {
			return entry.itemized.get();
		}
	}
	return nullptr;
}

[[nodiscard]] Itemized *Keep(
		const ResolvedKey &key,
		std::unique_ptr<Itemized> itemized) {
	auto &kept = KeptRing().kept;
	auto &next = KeptRing().next;

	for (auto i = int(kept.size()); i > kKeptParagraphs;) {
		--i;
		if (!kept[i].itemized || !kept[i].itemized->borrowers) {
			kept.erase(begin(kept) + i);
			if (next > i) {
				--next;
			}
		}
	}
	if (next >= int(kept.size())) {
		next = 0;
	}

	const auto result = itemized.get();
	const auto count = int(kept.size());
	for (auto i = 0; i != count; ++i) {
		const auto at = (next + i) % count;
		if (kept[at].itemized && kept[at].itemized->borrowers) {
			continue;
		}
		kept[at] = { key, std::move(itemized) };
		next = (at + 1) % count;
		return result;
	}

	kept.push_back({ key, std::move(itemized) });
	return result;
}

}

void Paragraph::resolve(
		not_null<const String*> t,
		int position,
		int length,
		bool baseRtl,
		int blockIndexHint,
		int blockIndexLimit,
		qreal ratio) {
	if (ready()) {
		return;
	}

	const auto key = ResolvedKey{
		.layoutId = t->_layoutId,
		.position = position,
		.length = length,
		.ratio = RatioKey(ratio),
		.blockIndexHint = blockIndexHint,
		.blockIndexLimit = blockIndexLimit,
		.baseRtl = baseRtl,
	};
	if (const auto kept = KeptFor(key)) {
		state().point(kept);
		return;
	}

	auto itemized = std::make_unique<Itemized>(Itemized{
		.text = Text(QStringView(t->_text).mid(position, length)),
		.position = position,
		.ratio = ratio,
		.length = length,
	});
	const auto raw = itemized.get();
	const auto keep = [&] {
		state().point(Keep(key, std::move(itemized)));
	};
	if (!length) {
		keep();
		return;
	}
	raw->levels.resize(length, uchar(baseRtl ? 1 : 0));

	const auto attributes = pango_attr_list_new();

	const auto blocks = &t->_blocks;
	const auto limit = (blockIndexLimit >= 0)
		? blockIndexLimit
		: int(blocks->size());
	for (auto i = blockIndexHint
		; i != limit && (*blocks)[i]->position() < position + length
		; ++i) {
		const auto block = (*blocks)[i].get();
		const auto from = std::max(int(block->position()) - position, 0);
		const auto till = std::min(
			((i + 1 < int(blocks->size()))
				? int((*blocks)[i + 1]->position())
				: (position + length)) - position,
			length);
		if (till <= from) {
			continue;
		}
		const auto start = raw->text.toUtf8(from);
		const auto end = raw->text.toUtf8(till);
		const auto font = WithFlags(t->_st->font, block->flags());

		const auto type = block->type();
		const auto object = (type == TextBlockType::Emoji)
			|| (type == TextBlockType::CustomEmoji)
			|| (type == TextBlockType::Skip);
		if (object) {
			auto rect = PangoRectangle{
				.width = ToPango(Fixed(block->objectWidth()), ratio),
				.height = ToPango(Fixed(font->height), ratio),
			};
			rect.y = -ToPango(Fixed(font->ascent), ratio);
			const auto shape = pango_attr_shape_new(&rect, &rect);
			shape->start_index = start;
			shape->end_index = end;
			pango_attr_list_insert(attributes, shape);

			continue;
		}

		const auto add = [&](PangoAttribute *attribute) {
			attribute->start_index = start;
			attribute->end_index = end;
			pango_attr_list_insert(attributes, attribute);
		};
		const auto description = FontDescription(font->f, ratio);
		add(pango_attr_font_desc_new(description));
		pango_font_description_free(description);
	}

	raw->items = pango_itemize_with_base_dir(
		Context(),
		baseRtl ? PANGO_DIRECTION_RTL : PANGO_DIRECTION_LTR,
		raw->text.data(),
		0,
		raw->text.size(),
		attributes,
		nullptr);
	pango_attr_list_unref(attributes);

	for (auto i = raw->items; i != nullptr; i = i->next) {
		const auto item = static_cast<PangoItem*>(i->data);
		raw->list.push_back(item);
		const auto from = raw->text.toUtf16(item->offset);
		const auto till = raw->text.toUtf16(item->offset + item->length);
		for (auto j = from; j != till; ++j) {
			raw->levels[j] = uchar(item->analysis.level);
		}
	}

	keep();
}

void Paragraph::elide(int position, int count, bool baseRtl) {
	state().elideAt = position;
}

constexpr auto kInlineCharacters = (256 * 40)
	/ (2 * sizeof(int) + sizeof(CharAttribute) + sizeof(uchar));

class LineAttributes final {
public:
	void set(not_null<const QString*> text) {
		_text = text;
	}
	[[nodiscard]] gsl::span<const CharAttribute> resolve();

private:
	const QString *_text = nullptr;
	QVarLengthArray<CharAttribute, kInlineCharacters> _list;
	bool _resolved = false;

};

gsl::span<const CharAttribute> LineAttributes::resolve() {
	if (_resolved) {
		return _list;
	}
	_resolved = true;

	const auto &text = *_text;
	const auto length = int(text.size());
	_list.resize(length + 1);

	auto buffer = QVarLengthArray<uchar, kInlineCharacters + 1>(length + 1);
	auto grapheme = QTextBoundaryFinder(
		QTextBoundaryFinder::Grapheme,
		text.constData(),
		length,
		buffer.data(),
		buffer.size());
	do {
		_list[grapheme.position()].graphemeBoundary = true;
	} while (grapheme.toNextBoundary() >= 0);

	auto line = QTextBoundaryFinder(
		QTextBoundaryFinder::Line,
		text.constData(),
		length,
		buffer.data(),
		buffer.size());
	do {
		_list[line.position()].lineBreak = true;
	} while (line.toNextBoundary() >= 0);

	for (auto i = 0; i != length; ++i) {
		_list[i].whiteSpace = text.at(i).isSpace();
	}
	return _list;
}

struct ClusterTables {
	QVarLengthArray<int, kInlineCharacters> xs;
	QVarLengthArray<int, kInlineCharacters> glyphs;
};

struct ShapeEntry {
	const Text *text = nullptr;

	int charFrom = 0;
	int clusterCount = 0;

	int endX = 0;

	int position = 0;
};

[[nodiscard]] const ShapeEntry &Entry(const std::byte *view) {
	return **std::launder(reinterpret_cast<const ShapeEntry* const*>(view));
}

struct LineShaper::Backend {
	Backend(
		not_null<const String*> t,
		Paragraph &paragraph,
		int offset,
		const QString &text,
		int blockIndexHint,
		int blockIndexLimit);
	~Backend();

	struct Piece {
		PangoItem *item = nullptr;
		bool own = false;
	};
	std::vector<Piece> items;

	[[nodiscard]] int itemPosition(const Piece &piece) const;
	[[nodiscard]] int itemLength(const Piece &piece) const;
	[[nodiscard]] const Text &pieceText(const Piece &piece) const;
	[[nodiscard]] int blockIndexAt(int position) const;

	[[nodiscard]] int clusterAt(const ShapeEntry &entry, int offset) const;
	[[nodiscard]] int glyphAt(const ShapeEntry &entry, int offset) const;
	[[nodiscard]] int xAt(
		const ShapeEntry &entry,
		int index,
		int length,
		int offset) const;
	[[nodiscard]] const CharAttribute *attributesAt(int index) const;

	const not_null<const String*> t;
	Itemized &paragraph;
	int elideAt = -1;

	std::optional<Text> ownText;
	const QString text;
	int offset = 0;


	int first = 0;

	std::vector<Item> list;
	QVarLengthArray<PangoGlyphString*> strings;
	QVarLengthArray<int> visualOrder;
	LineAttributes attributes;
	gsl::span<const CharAttribute> resolved;
	ClusterTables tables;
	std::vector<ShapeEntry> entries;
};

LineShaper::Backend::Backend(
	not_null<const String*> t,
	Paragraph &paragraph,
	int offset,
	const QString &text,
	int blockIndexHint,
	int blockIndexLimit)
: t(t)
, paragraph(*paragraph.state().itemized)
, elideAt(paragraph.state().elideAt)
, text(text)
, offset(offset) {
	++this->paragraph.borrowers;

	const auto &state = this->paragraph;
	const auto from = offset - state.position;
	if (from < 0
		|| from > state.length
		|| (elideAt >= 0 && elideAt < from)) {
		return;
	}
	const auto till = from + int(text.size());

	const auto inParagraph = std::clamp(
		(elideAt >= 0) ? std::min(elideAt, state.length) : state.length,
		from,
		till);
	const auto begins = ranges::upper_bound(
		state.list,
		from,
		ranges::less(),
		[&](PangoItem *item) {
			return state.text.toUtf16(item->offset + item->length);
		});
	const auto ends = end(state.list);
	for (auto i = begins; i != ends; ++i) {
		const auto item = *i;
		const auto start = state.text.toUtf16(item->offset);
		if (start >= inParagraph) {
			break;
		}
		const auto finish = state.text.toUtf16(item->offset + item->length);
		const auto copy = pango_item_copy(item);
		if (start < from) {
			const auto cut = state.text.toUtf8(from) - copy->offset;
			if (cut > 0 && cut < copy->length) {
				const auto points = g_utf8_strlen(
					state.text.data() + copy->offset,
					cut);
				pango_item_free(pango_item_split(copy, cut, points));
			}
		}
		if (finish > inParagraph) {
			const auto keep = state.text.toUtf8(inParagraph) - copy->offset;
			if (keep > 0 && keep < copy->length) {
				const auto points = g_utf8_strlen(
					state.text.data() + copy->offset,
					keep);
				const auto head = pango_item_split(copy, keep, points);
				pango_item_free(copy);
				items.push_back({ .item = head });
				continue;
			}
		}
		items.push_back({ .item = copy });
	}

	if (till > inParagraph) {
		const auto &own = ownText.emplace(text);
		const auto start = own.toUtf8(inParagraph - from);
		const auto level = state.levels.empty()
			? uchar(0)
			: state.levels[std::min(
				int(state.levels.size()) - 1,
				std::max(inParagraph - 1, 0))];
		const auto attributes = pango_attr_list_new();
		const auto description = FontDescription(
			t->_st->font->f,
			state.ratio);
		const auto attribute = pango_attr_font_desc_new(description);
		attribute->start_index = start;
		attribute->end_index = own.size();
		pango_attr_list_insert(attributes, attribute);
		pango_font_description_free(description);

		const auto tail = pango_itemize_with_base_dir(
			Context(),
			(level % 2) ? PANGO_DIRECTION_RTL : PANGO_DIRECTION_LTR,
			own.data(),
			start,
			own.size() - start,
			attributes,
			nullptr);
		pango_attr_list_unref(attributes);
		for (auto i = tail; i != nullptr; i = i->next) {
			items.push_back({
				.item = static_cast<PangoItem*>(i->data),
				.own = true,
			});
		}
		g_list_free(tail);
	}

	attributes.set(&this->text);

	list.reserve(items.size());
	auto kept = 0;
	for (auto i = 0, count = int(items.size()); i != count; ++i) {
		const auto &piece = items[i];
		const auto item = piece.item;
		const auto position = itemPosition(piece);
		const auto length = itemLength(piece);
		const auto block = blockIndexAt(position);
		const auto type = t->_blocks[block]->type();
		const auto space = (type == TextBlockType::Emoji)
			&& (position >= 0)
			&& (position < int(text.size()))
			&& text.at(position).isSpace();
		const auto object = !piece.own
			&& !space
			&& (type == TextBlockType::Emoji
				|| type == TextBlockType::CustomEmoji
				|| type == TextBlockType::Skip);

		if (object
			&& !list.empty()
			&& list.back().object
			&& (list.back().blockIndex == block)) {
			list.back().length += length;
			pango_item_free(item);
			continue;
		}
		items[kept++] = piece;
		list.push_back(Item{
			.position = position,
			.length = length,
			.blockIndex = block,
			.bidiLevel = uchar(item->analysis.level),
			.object = object,
			.newline = !piece.own && (type == TextBlockType::Newline),
		});
	}
	items.resize(kept);
}

const Text &LineShaper::Backend::pieceText(const Piece &piece) const {
	return piece.own ? *ownText : paragraph.text;
}

int LineShaper::Backend::itemPosition(const Piece &piece) const {
	const auto &from = pieceText(piece);
	const auto at = from.toUtf16(piece.item->offset);
	return piece.own ? at : (at + paragraph.position - offset);
}

int LineShaper::Backend::itemLength(const Piece &piece) const {
	const auto &from = pieceText(piece);
	return from.toUtf16(piece.item->offset + piece.item->length)
		- from.toUtf16(piece.item->offset);
}

int LineShaper::Backend::blockIndexAt(int position) const {
	const auto at = offset + position;
	const auto &blocks = t->_blocks;
	auto i = ranges::upper_bound(
		blocks,
		at,
		ranges::less(),
		[](const Block &block) { return int(block->position()); });
	return int((i == begin(blocks)) ? 0 : ((i - 1) - begin(blocks)));
}

LineShaper::Backend::~Backend() {
	--paragraph.borrowers;
	for (const auto &piece : items) {
		pango_item_free(piece.item);
	}
	for (const auto glyphs : strings) {
		if (glyphs) {
			pango_glyph_string_free(glyphs);
		}
	}
}

LineShaper::LineShaper(
	not_null<const String*> t,
	Paragraph &paragraph,
	int offset,
	const QString &text,
	int blockIndexHint,
	int blockIndexLimit) {
	static_assert(sizeof(Backend) <= sizeof(_storage));
	static_assert(alignof(Backend) <= alignof(std::max_align_t));
	new (_storage) Backend(
		t,
		paragraph,
		offset,
		text,
		blockIndexHint,
		blockIndexLimit);
}

LineShaper::~LineShaper() {
	backend().~Backend();
}

LineShaper::Backend &LineShaper::backend() {
	return *std::launder(reinterpret_cast<Backend*>(_storage));
}

const LineShaper::Backend &LineShaper::backend() const {
	return *std::launder(reinterpret_cast<const Backend*>(_storage));
}

int LineShaper::findItem(int position) const {
	const auto &list = backend().list;
	for (auto i = 0, count = int(list.size()); i != count; ++i) {
		if (position < list[i].position + list[i].length) {
			return (position < list[i].position) ? -1 : i;
		}
	}
	return -1;
}

int LineShaper::itemCount() const {
	return int(backend().entries.size());
}

Item LineShaper::item(int index) const {
	return backend().list[backend().first + index];
}

CharAttribute LineShaper::attribute(int position) const {
	Expects(!backend().resolved.empty());

	return backend().resolved[position];
}

gsl::span<const int> LineShaper::visualOrder() const {
	return backend().visualOrder;
}

int LineShaper::blockIndex(int position) const {
	return backend().blockIndexAt(position);
}

void LineShaper::shapeRange(
		int firstItem,
		int lastItem,
		bool withAttributes) {
	Expects(backend().entries.empty());

	auto &backend = this->backend();
	const auto count = lastItem - firstItem + 1;
	backend.first = firstItem;
	backend.entries.assign(count, ShapeEntry());
	backend.strings.resize(count);
	if (withAttributes) {
		backend.resolved = backend.attributes.resolve();
	}
	backend.tables.xs.clear();
	backend.tables.glyphs.clear();

	auto skipIndex = -1;
	auto characters = 0;
	for (auto i = 0; i != count; ++i) {
		const auto &piece = backend.items[firstItem + i];
		const auto item = piece.item;
		auto &drawn = backend.list[firstItem + i];
		characters += drawn.length;
		if (backend.t->_blocks[drawn.blockIndex]->type()
			== TextBlockType::Skip) {
			item->analysis.level = 0;
			drawn.bidiLevel = 0;
			skipIndex = i;
		}
		const auto glyphs = pango_glyph_string_new();
		backend.strings[i] = glyphs;
		if (drawn.object) {
			const auto block = backend.t->_blocks[drawn.blockIndex].get();
			drawn.width = Fixed(block->objectWidth());
			continue;
		}
		const auto &text = backend.pieceText(piece);
		Shape(
			text.data() + item->offset,
			item->length,
			text.data(),
			text.size(),
			&item->analysis,
			glyphs);

		auto ink = PangoRectangle();
		auto logical = PangoRectangle();
		pango_glyph_string_extents(glyphs, item->analysis.font, &ink, &logical);
		const auto ratio = backend.paragraph.ratio;
		drawn.width = FromPango(logical.width, ratio);
		drawn.ascent = FromPango(-logical.y, ratio).toInt();
		drawn.descent = FromPango(logical.height + logical.y, ratio).toInt();
	}
	backend.tables.xs.reserve(characters);
	backend.tables.glyphs.reserve(characters);

	backend.visualOrder.resize(count);
	ReorderVisually(
		gsl::span(backend.list).subspan(firstItem, count),
		backend.visualOrder);
	if (style::RightToLeft() && skipIndex == count - 1) {
		for (auto i = count; i > 1;) {
			--i;
			backend.visualOrder[i] = backend.visualOrder[i - 1];
		}
		backend.visualOrder[0] = skipIndex;
	}
}

ShapedItem LineShaper::shape(int index) {
	auto &backend = this->backend();
	const auto &drawn = backend.list[backend.first + index];
	auto &entry = backend.entries[index];
	const auto result = [&] {
		const auto view = &std::as_const(entry);
		return ShapedItem(
			this,
			index,
			drawn.length,
			(drawn.bidiLevel % 2) != 0,
			bytes::object_as_span(&view));
	};
	if (entry.text) {
		return result();
	}
	const auto &piece = backend.items[backend.first + index];
	const auto item = piece.item;
	entry.text = &backend.pieceText(piece);
	entry.position = entry.text->toUtf16(item->offset);

	auto &tables = backend.tables;
	entry.charFrom = int(tables.glyphs.size());
	const auto glyphs = backend.strings[index];
	const auto length = drawn.length;
	tables.xs.resize(entry.charFrom + length);
	tables.glyphs.resize(entry.charFrom + length);
	const auto edges = tables.xs.data() + entry.charFrom;
	const auto firsts = tables.glyphs.data() + entry.charFrom;

	const auto rtl = (drawn.bidiLevel % 2) != 0;
	const auto base = entry.position;
	auto x = 0;
	auto cluster = -1;
	auto start = 0;
	auto edge = 0;
	auto first = -1;
	const auto close = [&](int till) {
		for (auto i = start; i < till && i < length; ++i) {
			edges[i] = edge;
			firsts[i] = first;
		}
	};
	const auto add = [&](int index) {
		if (glyphs->log_clusters[index] != cluster) {
			cluster = glyphs->log_clusters[index];
			const auto at = entry.text->toUtf16(item->offset + cluster) - base;
			if (first < 0 || at != start) {
				close(at);
				start = at;
				edge = x;
				first = index;
				++entry.clusterCount;
				return;
			}
		}
		first = std::min(first, index);
	};
	if (rtl) {
		for (auto i = 0; i != glyphs->num_glyphs; ++i) {
			x += glyphs->glyphs[i].geometry.width;
		}
		for (auto i = glyphs->num_glyphs; i != 0;) {
			add(--i);
			x -= glyphs->glyphs[i].geometry.width;
		}
		entry.endX = 0;
	} else {
		for (auto i = 0; i != glyphs->num_glyphs; ++i) {
			add(i);
			x += glyphs->glyphs[i].geometry.width;
		}
		entry.endX = x;
	}
	close(length);
	return result();
}


int LineShaper::Backend::clusterAt(
		const ShapeEntry &entry,
		int offset) const {
	const auto byte = entry.text->toUtf8(entry.position + offset);
	const auto at = entry.text->toUtf16(byte) - entry.position;
	const auto firsts = tables.glyphs.data() + entry.charFrom;
	const auto starts = (firsts[at] >= 0)
		&& (!at || firsts[at] != firsts[at - 1]);
	return starts ? (entry.charFrom + at) : -1;
}

int LineShaper::Backend::glyphAt(const ShapeEntry &entry, int offset) const {
	const auto cluster = clusterAt(entry, offset);
	return (cluster < 0) ? -1 : tables.glyphs[cluster];
}

int LineShaper::Backend::xAt(
		const ShapeEntry &entry,
		int index,
		int length,
		int offset) const {
	if (!entry.clusterCount) {
		return 0;
	} else if (offset >= length) {
		return entry.endX;
	}
	const auto cluster = clusterAt(entry, offset);
	if (cluster >= 0) {
		return tables.xs[cluster];
	}

	const auto item = items[first + index].item;
	const auto byte = entry.text->toUtf8(entry.position + offset)
		- entry.text->toUtf8(entry.position);
	auto result = 0;
	pango_glyph_string_index_to_x(
		strings[index],
		const_cast<char*>(entry.text->data() + item->offset),
		item->length,
		&item->analysis,
		byte,
		FALSE,
		&result);
	return result;
}

const CharAttribute *LineShaper::Backend::attributesAt(int index) const {
	return resolved.data() + list[first + index].position;
}

Fixed ShapedItem::width() const {
	return width(0, _length);
}

Fixed ShapedItem::width(int fromOffset, int tillOffset) const {
	if (fromOffset >= tillOffset) {
		return {};
	}
	const auto &backend = _shaper->backend();
	const auto &entry = Entry(_view);
	const auto from = backend.xAt(entry, _index, _length, fromOffset);
	const auto till = backend.xAt(entry, _index, _length, tillOffset);
	return FromPango(
		_rtl ? (from - till) : (till - from),
		backend.paragraph.ratio);
}

int ShapedItem::clusterEnd(int offset, int tillOffset) const {
	const auto &entry = Entry(_view);
	const auto firsts = _shaper->backend().tables.glyphs.data()
		+ entry.charFrom;
	for (auto i = offset + 1; i < tillOffset; ++i) {
		if (firsts[i] != firsts[offset]) {
			return i;
		}
	}
	return tillOffset;
}

int ShapedItem::cutEnd(int offset, int tillOffset) const {
	Expects(!_shaper->backend().resolved.empty());

	const auto attributes = _shaper->backend().attributesAt(_index);
	auto result = offset + 1;
	while (result < tillOffset && !attributes[result].graphemeBoundary) {
		++result;
	}
	return std::max(result, clusterEnd(offset, tillOffset));
}

ShapedItem::Hit ShapedItem::hitTest(
		Fixed x,
		int fromOffset,
		int tillOffset) const {
	Expects(!_shaper->backend().resolved.empty());

	const auto attributes = _shaper->backend().attributesAt(_index);
	auto position = _rtl ? width(fromOffset, tillOffset) : Fixed();
	auto letters = QVarLengthArray<int, 16>();
	for (auto ch = fromOffset; ch < tillOffset;) {
		const auto clusterEnd = this->clusterEnd(ch, tillOffset);
		const auto clusterWidth = width(ch, clusterEnd);
		letters.clear();
		for (auto i = ch; i != clusterEnd; ++i) {
			if (attributes[i].graphemeBoundary) {
				letters.push_back(i);
			}
		}
		if (letters.isEmpty()) {
			letters.push_back(ch);
		}
		const auto count = int(letters.size());
		const auto origin = position;
		const auto at = [&](int part, int of) {
			const auto shift = clusterWidth * part / of;
			return _rtl ? (origin - shift) : (origin + shift);
		};
		for (auto k = 0; k != count; ++k) {
			const auto from = letters[k];
			const auto till = (k + 1 != count) ? letters[k + 1] : clusterEnd;
			const auto edge = at(k + 1, count);
			const auto inside = _rtl ? (x >= edge) : (x < edge);
			if (inside) {
				const auto middle = at(2 * k + 1, 2 * count);
				const auto before = _rtl ? (x >= middle) : (x < middle);
				return { before ? from : (till - 1), !before };
			}
		}
		position = _rtl ? (origin - clusterWidth) : (origin + clusterWidth);
		ch = clusterEnd;
	}
	return (tillOffset > fromOffset)
		? Hit{ tillOffset - 1, true }
		: Hit{ fromOffset, false };
}

bool ShapedItem::invisibleAt(int offset) const {
	if (offset < 0 || offset >= _length) {
		return false;
	}
	const auto &backend = _shaper->backend();
	const auto glyph = backend.glyphAt(Entry(_view), offset);
	return (glyph >= 0)
		&& (backend.strings[_index]->glyphs[glyph].glyph == PANGO_GLYPH_EMPTY);
}

Fixed ShapedItem::rightBearingBefore(int offset) const {
	if (offset <= 0 || offset > _length) {
		return {};
	}
	const auto &backend = _shaper->backend();
	const auto glyph = backend.glyphAt(Entry(_view), offset - 1);
	if (glyph < 0) {
		return {};
	}
	const auto item = backend.items[backend.first + _index].item;
	auto ink = PangoRectangle();
	auto logical = PangoRectangle();
	pango_font_get_glyph_extents(
		item->analysis.font,
		backend.strings[_index]->glyphs[glyph].glyph,
		&ink,
		&logical);
	const auto bearing = logical.width - (ink.x + ink.width);
	return (bearing < 0)
		? FromPango(bearing, backend.paragraph.ratio)
		: Fixed();
}

void ShapedItem::draw(
		QPainter &p,
		QPointF at,
		int fromOffset,
		int tillOffset,
		const QFont &font) const {
	if (fromOffset >= tillOffset) {
		return;
	}
	const auto &backend = _shaper->backend();
	const auto &entry = Entry(_view);
	const auto item = backend.items[backend.first + _index].item;
	const auto glyphs = backend.strings[_index];
	const auto from = entry.text->toUtf8(entry.position + fromOffset)
		- item->offset;
	const auto till = entry.text->toUtf8(entry.position + tillOffset)
		- item->offset;

	const auto whole = (fromOffset <= 0) && (tillOffset >= _length);
	const auto part = whole ? glyphs : pango_glyph_string_new();
	const auto guard = gsl::finally([&] {
		if (!whole) {
			pango_glyph_string_free(part);
		}
	});
	for (auto i = 0; !whole && i != glyphs->num_glyphs; ++i) {
		const auto cluster = glyphs->log_clusters[i];
		if (cluster >= from && cluster < till) {
			const auto index = part->num_glyphs;
			pango_glyph_string_set_size(part, index + 1);
			part->glyphs[index] = glyphs->glyphs[i];
			part->log_clusters[index] = cluster - from;
		}
	}
	if (!part->num_glyphs) {
		return;
	}

	auto ink = PangoRectangle();
	auto logical = PangoRectangle();
	pango_glyph_string_extents(part, item->analysis.font, &ink, &logical);
	if (ink.width <= 0 || ink.height <= 0) {
		return;
	}

	const auto ratio = backend.paragraph.ratio;

	auto lines = Lines();
	if (font.underline() || font.strikeOut()) {
		const auto metrics = pango_font_get_metrics(item->analysis.font, nullptr);
		const auto guardMetrics = gsl::finally([&] {
			pango_font_metrics_unref(metrics);
		});
		const auto advance = backend.xAt(entry, _index, _length, tillOffset)
			- backend.xAt(entry, _index, _length, fromOffset);
		const auto line = [&](int position, int thickness) {
			lines.push_back(QRect(
				std::min(0, _rtl ? -advance : 0),
				-position,
				std::abs(advance),
				std::max(thickness, PANGO_SCALE)));
		};
		if (font.underline()) {
			line(
				pango_font_metrics_get_underline_position(metrics),
				pango_font_metrics_get_underline_thickness(metrics));
		}
		if (font.strikeOut()) {
			line(
				pango_font_metrics_get_strikethrough_position(metrics),
				pango_font_metrics_get_strikethrough_thickness(metrics));
		}
	}

	if (!drawInPlace(p, at, item->analysis.font, part, ink, lines)) {
		const auto full = p.deviceTransform();
		const auto rest = QTransform::fromScale(1. / ratio, 1. / ratio) * full;
		const auto turn = (full.type() < QTransform::TxProject)
			? QTransform(rest.m11(), rest.m12(), rest.m21(), rest.m22(), 0, 0)
			: QTransform();
		auto origin = full.map(at);
		if (rest.type() <= QTransform::TxTranslate) {
			origin.setY(std::round(origin.y()));
			if (!SupportsSubpixelPositions(item->analysis.font)) {
				origin.setX(std::round(origin.x()));
			}
		}
		const auto whole = QPointF(std::floor(origin.x()), std::floor(origin.y()));

		const auto recording = cairo_recording_surface_create(
			CAIRO_CONTENT_COLOR_ALPHA,
			nullptr);
		const auto record = cairo_create(recording);

		const auto color = p.pen().color();
		cairo_set_source_rgba(
			record,
			color.redF(),
			color.greenF(),
			color.blueF(),
			color.alphaF());
		const auto turning = cairo_matrix_t{
			.xx = turn.m11(),
			.yx = turn.m12(),
			.xy = turn.m21(),
			.yy = turn.m22(),
		};
		cairo_translate(record, origin.x() - whole.x(), origin.y() - whole.y());
		cairo_transform(record, &turning);
		cairo_move_to(record, 0, 0);
		ShowGlyphs(record, item->analysis.font, part, ink, false);
		FillLines(record, QPointF(), lines);
		cairo_destroy(record);
		auto inkX = 0.;
		auto inkY = 0.;
		auto inkWidth = 0.;
		auto inkHeight = 0.;
		cairo_recording_surface_ink_extents(
			recording,
			&inkX,
			&inkY,
			&inkWidth,
			&inkHeight);
		const auto left = int(std::floor(inkX));
		const auto top = int(std::floor(inkY));
		const auto width = int(std::ceil(inkX + inkWidth)) - left;
		const auto height = int(std::ceil(inkY + inkHeight)) - top;
		if (width <= 0 || height <= 0) {
			cairo_surface_destroy(recording);
			return;
		}

		auto image = QImage(width, height, QImage::Format_ARGB32_Premultiplied);
		image.fill(Qt::transparent);

		const auto surface = cairo_image_surface_create_for_data(
			image.bits(),
			CAIRO_FORMAT_ARGB32,
			width,
			height,
			int(image.bytesPerLine()));
		const auto context = cairo_create(surface);
		cairo_set_operator(context, CAIRO_OPERATOR_SOURCE);
		cairo_set_source_surface(context, recording, -left, -top);
		cairo_paint(context);
		cairo_destroy(context);
		cairo_surface_destroy(surface);
		cairo_surface_destroy(recording);
		image.setDevicePixelRatio(ratio);

		const auto place = whole + QPointF(left, top);
		auto invertible = false;
		p.save();
		p.setWorldTransform(QTransform());
		const auto base = p.deviceTransform().inverted(&invertible);
		if (invertible) {
			p.drawImage(base.map(place), image);
		}
		p.restore();
	}
}

QString FontPath(const QString &path) {
	const auto directory = Ui::Integration::Instance().fontsCacheFolder();
	if (directory.isEmpty()) {
		return QString();
	} else if (!QDir().mkpath(directory)) {
		const auto error = qt_error_string();
		LOG(("Font Error: could not create '%1': %2.").arg(
			directory,
			error));
		return QString();
	}
	const auto result = directory + '/' + QFileInfo(path).fileName();
	QFile existing(result);
	if (!existing.remove() && existing.exists()) {
		LOG(("Font Error: could not remove '%1': %2.").arg(
			result,
			existing.errorString()));
		return QString();
	}
	QFile file(path);
	if (!file.copy(result)) {
		LOG(("Font Error: could not write '%1': %2.").arg(
			result,
			file.errorString()));
		return QString();
	}
	ExtractedFonts.push_back(result);
	return result;
}

}
