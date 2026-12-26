// Copyright @Radolyn, 2026
#include "trianglegram/features/forward/trianglegram_sync.h"
#include "base/base_file_utilities.h"

namespace TriangleGramSync {
namespace {
QString GeneratedDocumentName(not_null<DocumentData*> document, const QString &prefix, const QString &extension) {
    return prefix + QString::number(document->getDC()) + u"_"_q + QString::number(document->id) + extension;
}
[[nodiscard]] QString DocumentFileName(not_null<DocumentData*> document) {
	if (!document->filename().isEmpty()) {
		return base::FileNameFromUserString(document->filename());
	}
	if (document->isVoiceMessage()) {
		return GeneratedDocumentName(document, u"audio_"_q, u".ogg"_q);
	}
	if (document->isVideoMessage()) {
		return GeneratedDocumentName(document, u"round_"_q, u".mp4"_q);
	}
	if (document->isGifv()) {
		return GeneratedDocumentName(document, u"gif_"_q, u".gif"_q);
	}
	if (document->isVideoFile()) {
		return GeneratedDocumentName(document, u"video_"_q, u".mp4"_q);
	}
	return {};
}

}
QString documentFileName(not_null<DocumentData*> document) {
    return DocumentFileName(document);
}
}
