#pragma once

#include "editor/photo_editor_common.h"
#include "media/media_video_encode.h"

namespace Editor {

struct VideoModifications {
	PhotoModifications geometry;
	crl::time from = 0;
	crl::time till = 0;
	crl::time cover = 0;
	int quality = 0;
	bool gif = false;
};

struct VideoEditorData {
	EditorData editor;

	QString hint;

	QSize exactSize;

	crl::time maxDuration = 0;
	crl::time minDuration = 0;
	float64 fpsLimit = 0.;
	bool removeAudio = false;
	bool allowQuality = false;
	bool webmSticker = false;
	bool transcodeAlways = false;
};

[[nodiscard]] QSize EditedFrameSize(
	QSize dimensions,
	const PhotoModifications &geometry);

[[nodiscard]] bool VideoEdited(
	const VideoModifications &modifications,
	QSize dimensions,
	crl::time duration,
	bool hasAudio);

[[nodiscard]] Media::Encode::VideoSource ComposeVideoSource(
	const QString &path,
	const VideoModifications &modifications,
	const VideoEditorData &data,
	bool coverNeeded);

[[nodiscard]] QImage ExtractCoverImage(
	const QString &path,
	const QByteArray &content,
	const VideoModifications &modifications,
	QSize dimensions,
	int side);

}
