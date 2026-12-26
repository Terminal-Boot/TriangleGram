#pragma once

namespace Editor {

struct VideoQualityLevel {
	int shorterSide = 0;
	QSize resolution;

	friend inline bool operator==(
		const VideoQualityLevel &,
		const VideoQualityLevel &) = default;
};

[[nodiscard]] std::vector<VideoQualityLevel> VideoQualityLevels(QSize edited);

[[nodiscard]] QString VideoQualityLabel(const VideoQualityLevel &level);

}
