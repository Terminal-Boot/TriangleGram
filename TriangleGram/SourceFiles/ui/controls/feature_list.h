#pragma once

namespace style {
struct FlatLabel;
}

namespace st {
extern const style::FlatLabel &infoStarsFeatureTitle;
extern const style::FlatLabel &infoStarsFeatureAbout;
}

namespace Ui::Text {
struct MarkedContext;
}

namespace Ui {

class RpWidget;

struct FeatureListEntry {
	const style::icon &icon;
	QString title;
	TextWithEntities about;
	bool similarLines = false;
};

[[nodiscard]] object_ptr<RpWidget> MakeFeatureListEntry(
	QWidget *parent,
	FeatureListEntry feature,
	const Text::MarkedContext &context = {},
	const style::FlatLabel &stTitle = st::infoStarsFeatureTitle,
	const style::FlatLabel &stAbout = st::infoStarsFeatureAbout);

}
