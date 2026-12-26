#include "trianglegram/ui/trianglegram_logo.h"

#include "trianglegram/trianglegram_settings.h"
#include "styles/style_trianglegram_styles.h"
#include "ui/painter.h"
#include "ui/rect.h"
#include "window/themes/window_theme.h"

#include <QtCore/QFile>
#include <cmath>

static QString LAST_LOADED_NAME;
static QImage LAST_LOADED;
static QImage LAST_LOADED_PAD;

namespace TriangleGramAssets {
namespace {

struct ThemeColors {
	QColor bg1;
	QColor bg2;
	QColor fg1;
	QColor fg2;
};

[[nodiscard]] ThemeColors ColorsFor(const QString &name) {
	if (name == ALT_ICON) {
		return { QColor(0x0A, 0x16, 0x28), QColor(0x10, 0x2A, 0x4C), QColor(0x60, 0xA5, 0xFA), QColor(0x25, 0x63, 0xEB) };
	} else if (name == DISCORD_ICON) {
		return { QColor(0x58, 0x65, 0xF2), QColor(0x40, 0x4E, 0xED), QColor(0xFF, 0xFF, 0xFF), QColor(0xE0, 0xE7, 0xFF) };
	} else if (name == SPOTIFY_ICON) {
		return { QColor(0x0B, 0x19, 0x14), QColor(0x13, 0x2A, 0x21), QColor(0x34, 0xD3, 0x99), QColor(0x10, 0xB9, 0x81) };
	} else if (name == EXTERA_ICON) {
		return { QColor(0x1F, 0x0B, 0x14), QColor(0x33, 0x10, 0x20), QColor(0xFB, 0x71, 0x85), QColor(0xE1, 0x1D, 0x48) };
	} else if (name == NOTHING_ICON) {
		return { QColor(0x12, 0x12, 0x14), QColor(0x1E, 0x1E, 0x22), QColor(0xF4, 0xF4, 0xF5), QColor(0xA1, 0xA1, 0xAA) };
	} else if (name == BARD_ICON) {
		return { QColor(0x14, 0x11, 0x26), QColor(0x1F, 0x19, 0x3D), QColor(0x22, 0xD3, 0xEE), QColor(0xEC, 0x48, 0x99) };
	} else if (name == YAPLUS_ICON) {
		return { QColor(0x1C, 0x12, 0x08), QColor(0x2E, 0x1D, 0x0C), QColor(0xFB, 0xBF, 0x24), QColor(0xEA, 0x58, 0x0C) };
	} else if (name == WIN95_ICON) {
		return { QColor(0x08, 0x1C, 0x1E), QColor(0x0F, 0x32, 0x36), QColor(0x2D, 0xD4, 0xBF), QColor(0x0D, 0x94, 0x88) };
	} else if (name == CHIBI_ICON) {
		return { QColor(0xF8, 0xFA, 0xFC), QColor(0xE2, 0xE8, 0xF0), QColor(0x7C, 0x3A, 0xED), QColor(0x4C, 0x1D, 0x95) };
	} else if (name == CHIBI2_ICON) {
		return { QColor(0x06, 0xB6, 0xD4), QColor(0x25, 0x63, 0xEB), QColor(0xFF, 0xFF, 0xFF), QColor(0xE0, 0xF2, 0xFE) };
	} else if (name == EXTERA2_ICON) {
		return { QColor(0x93, 0x33, 0xEA), QColor(0x43, 0x38, 0xCA), QColor(0xFF, 0xFF, 0xFF), QColor(0xF3, 0xE8, 0xFF) };
	}
	return { QColor(0x12, 0x13, 0x20), QColor(0x1C, 0x1E, 0x32), QColor(0xA7, 0x8B, 0xFA), QColor(0x7C, 0x3A, 0xED) };
}

[[nodiscard]] const QImage &BaseMask() {
	static auto mask = [] {
		auto src = QImage(u":/gui/art/trianglegram/icon-dark.png"_q);
		if (src.isNull()) {
			return QImage();
		}
		src = src.convertToFormat(QImage::Format_ARGB32).scaled(
			256,
			256,
			Qt::KeepAspectRatio,
			Qt::SmoothTransformation);
		auto result = QImage(256, 256, QImage::Format_ARGB32);
		const auto br = 15.f;
		const auto bg = 16.f;
		const auto bb = 28.f;
		const auto dr = 130.f;
		const auto dg = 78.f;
		const auto db = 225.f;
		const auto norm = dr * dr + dg * dg + db * db;
		for (auto y = 0; y != 256; ++y) {
			const auto sline = reinterpret_cast<const QRgb*>(src.constScanLine(y));
			const auto dline = reinterpret_cast<QRgb*>(result.scanLine(y));
			for (auto x = 0; x != 256; ++x) {
				const auto c = sline[x];
				const auto t = std::clamp(
					((qRed(c) - br) * dr + (qGreen(c) - bg) * dg + (qBlue(c) - bb) * db) / norm,
					0.f,
					1.f);
				const auto a = int(std::round(t * 255.f));
				dline[x] = qRgba(255, 255, 255, a);
			}
		}
		return result;
	}();
	return mask;
}

[[nodiscard]] QImage RenderThemedIcon(const QString &name, int pixelSize) {
	const auto colors = ColorsFor(name);
	const auto &mask = BaseMask();
	auto canvas = QImage(256, 256, QImage::Format_ARGB32_Premultiplied);
	canvas.fill(Qt::transparent);
	{
		auto p = QPainter(&canvas);
		auto hq = PainterHighQualityEnabler(p);
		auto bgGrad = QLinearGradient(0, 0, 256, 256);
		bgGrad.setColorAt(0., colors.bg1);
		bgGrad.setColorAt(1., colors.bg2);
		p.setPen(Qt::NoPen);
		p.setBrush(bgGrad);
		p.drawRoundedRect(QRect(8, 8, 240, 240), 58, 58);

		if (!mask.isNull()) {
			auto fgImg = QImage(256, 256, QImage::Format_ARGB32_Premultiplied);
			fgImg.fill(Qt::transparent);
			{
				auto fp = QPainter(&fgImg);
				auto fgGrad = QLinearGradient(32, 32, 224, 224);
				fgGrad.setColorAt(0., colors.fg1);
				fgGrad.setColorAt(1., colors.fg2);
				fp.fillRect(QRect(0, 0, 256, 256), fgGrad);
				fp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
				fp.drawImage(0, 0, mask);
			}
			p.drawImage(0, 0, fgImg);
		}
		p.setPen(QPen(QColor(255, 255, 255, 28), 2.));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(QRectF(9., 9., 238., 238.), 57., 57.);
	}
	if (pixelSize == 256) {
		return canvas;
	}
	return canvas.scaled(
		pixelSize,
		pixelSize,
		Qt::KeepAspectRatio,
		Qt::SmoothTransformation);
}

}

QString appIcoPath() {
	const auto &settings = TriangleGramSettings::getInstance();
	return cWorkingDir()
		+ u"tdata/TriangleGram-"_q
		+ settings.appIcon()
		+ u".ico"_q;
}

void loadAppIco() {
	const auto &settings = TriangleGramSettings::getInstance();
	const auto iconPath = appIcoPath();

	auto f = QFile(iconPath);
	if (f.exists()) {
		f.setPermissions(QFile::WriteOther);
		f.remove();
	}
	f.close();
	QFile::copy(qsl(":/gui/art/trianglegram/%1/app_icon.ico").arg(settings.appIcon()), iconPath);
}

QImage CreateImage(const QString &name, const QSize resultImageSize, const int padding) {
	const auto ratio = style::DevicePixelRatio();
	const auto iconSize = resultImageSize.shrunkBy(QMargins(padding, padding, padding, padding));
	const auto themed = RenderThemedIcon(name, std::max(iconSize.width(), iconSize.height()) * ratio);
	auto res = QImage(
		resultImageSize * ratio,
		QImage::Format_ARGB32_Premultiplied);
	res.setDevicePixelRatio(ratio);
	res.fill(Qt::transparent);
	{
		auto p = QPainter(&res);
		p.drawImage(QRect(padding, padding, iconSize.width(), iconSize.height()), themed);
	}
	return res;
}

void loadIcons() {
	const auto &settings = TriangleGramSettings::getInstance();
	const auto iconName = settings.appIcon();
	if (LAST_LOADED_NAME != iconName || LAST_LOADED.isNull()) {
		LAST_LOADED_NAME = iconName;
		LAST_LOADED = CreateImage(iconName, Size(256), 0);
		LAST_LOADED_PAD = CreateImage(iconName, Size(256), 12);
	}
}

QImage loadPreview(const QString &name) {
	return CreateImage(name, Size(st::iconPickerIconSize), st::iconPickerImagePadding);
}

QString currentAppLogoName() {
	loadIcons();
	return LAST_LOADED_NAME;
}

QImage currentAppLogo() {
	loadIcons();
	return LAST_LOADED;
}

QImage currentAppLogoPad() {
	loadIcons();
	return LAST_LOADED_PAD;
}

}
