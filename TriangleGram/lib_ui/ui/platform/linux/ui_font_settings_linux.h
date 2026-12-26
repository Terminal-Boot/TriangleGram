#pragma once

namespace Ui::Platform {

enum class FontAntialias : uchar {
	None,
	Grayscale,
	Subpixel,
};

enum class FontHinting : uchar {
	None,
	Slight,
	Medium,
	Full,
};

enum class FontSubpixelOrder : uchar {
	Rgb,
	Bgr,
	Vrgb,
	Vbgr,
};

struct FontRenderSettings {
	std::optional<FontAntialias> antialias;
	std::optional<FontHinting> hinting;
	std::optional<FontSubpixelOrder> subpixelOrder;

	friend inline bool operator==(
		const FontRenderSettings &,
		const FontRenderSettings &) = default;
};

[[nodiscard]] FontRenderSettings FontSettings();

[[nodiscard]] rpl::producer<> FontSettingsChanges();

}
