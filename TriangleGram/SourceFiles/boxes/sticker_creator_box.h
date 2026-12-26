#pragma once

#include "data/stickers/data_stickers.h"

class DocumentData;

namespace ChatHelpers {
class Show;
}

namespace Ui {
class GenericBox;
}

namespace Api {

void OpenCreateStickerFlow(
	std::shared_ptr<ChatHelpers::Show> show,
	StickerSetIdentifier set,
	Fn<void(MTPmessages_StickerSet)> done = nullptr);

void OpenCreateEmojiFlow(
	std::shared_ptr<ChatHelpers::Show> show,
	StickerSetIdentifier set,
	Fn<void(MTPmessages_StickerSet)> done = nullptr);

[[nodiscard]] bool AdaptStickerToEmoji(
	std::shared_ptr<ChatHelpers::Show> show,
	StickerSetIdentifier set,
	not_null<DocumentData*> document,
	Fn<void(MTPmessages_StickerSet)> done = nullptr);

[[nodiscard]] bool AdaptGifToSet(
	std::shared_ptr<ChatHelpers::Show> show,
	StickerSetIdentifier set,
	not_null<DocumentData*> document,
	Data::StickersType type,
	Fn<void(MTPmessages_StickerSet)> done = nullptr);

}
