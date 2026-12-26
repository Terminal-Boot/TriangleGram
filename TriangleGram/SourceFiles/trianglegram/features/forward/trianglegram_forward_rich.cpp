// Copyright @Radolyn, 2026
#include "trianglegram/features/forward/trianglegram_forward_rich.h"

#include "trianglegram/features/forward/trianglegram_sync.h"
#include "trianglegram/utils/telegram_helpers.h"
#include "base/flat_map.h"
#include "apiwrap.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "history/history.h"
#include "iv/iv_rich_message_serializer.h"
#include "iv/iv_rich_page.h"
#include "storage/localimageloader.h"

namespace TriangleGramForward {
namespace {

using Block = Iv::RichPage::Block;
using BlockKind = Iv::RichPage::BlockKind;

struct RichMedia
{
	base::flat_map<PhotoId, not_null<PhotoData*>> photos;
	base::flat_map<DocumentId, not_null<DocumentData*>> documents;
};

[[nodiscard]] PhotoData *resolvePhoto(not_null<Main::Session*> session, PhotoId id, PhotoData *photo) {
	return photo ? photo : (id ? session->data().photo(id).get() : nullptr);
}

[[nodiscard]] DocumentData *resolveDocument(not_null<Main::Session*> session,
											DocumentId id,
											DocumentData *document) {
	return document ? document : (id ? session->data().document(id).get() : nullptr);
}

[[nodiscard]] bool isSerializableKind(BlockKind kind) {
	switch (kind) {
	case BlockKind::Unsupported:
	case BlockKind::AuthorDate:
	case BlockKind::Embed:
	case BlockKind::EmbedPost:
	case BlockKind::Channel:
	case BlockKind::RelatedArticles:
		return false;
	default:
		return true;
	}
}

void collectMedia(not_null<Main::Session*> session, const std::vector<Block> &blocks, RichMedia &media) {
	const auto addPhoto = [&](PhotoId id, PhotoData *photo)
	{
		if (const auto resolved = resolvePhoto(session, id, photo)) {
			media.photos.emplace(resolved->id, resolved);
		}
	};
	const auto addDocument = [&](DocumentId id, DocumentData *document)
	{
		if (const auto resolved = resolveDocument(session, id, document)) {
			media.documents.emplace(resolved->id, resolved);
		}
	};

	for (const auto &block : blocks) {
		if (!isSerializableKind(block.kind)) {
			continue;
		}

		switch (block.kind) {
		case BlockKind::Photo:
			addPhoto(block.photoId, block.photo);
			break;
		case BlockKind::Video:
		case BlockKind::Audio:
		case BlockKind::File:
			addDocument(block.documentId, block.document);
			break;
		case BlockKind::GroupedMedia:
			for (const auto &item : block.mediaItems) {
				if (item.kind == BlockKind::Photo) {
					addPhoto(item.photoId, item.photo);
				} else if (item.kind == BlockKind::Video) {
					addDocument(item.documentId, item.document);
				}
			}
			break;
		default:
			break;
		}

		collectMedia(session, block.blocks, media);
		for (const auto &item : block.listItems) {
			collectMedia(session, item.blocks, media);
		}
	}
}

void sanitizeRichText(Iv::RichPage::RichText &text) {
	text.anchorId = QString();
	text.anchorIds.clear();
	const auto autolink = [](const EntityInText &entity)
	{
		switch (entity.type()) {
		case EntityType::Mention:
		case EntityType::Hashtag:
		case EntityType::BotCommand:
		case EntityType::Cashtag:
		case EntityType::Url:
		case EntityType::Email:
		case EntityType::Phone:
		case EntityType::BankCard:
			return true;
		default:
			return false;
		}
	};
	const auto removed = std::ranges::remove_if(text.text.entities, autolink);
	text.text.entities.erase(removed.begin(), removed.end());
}

[[nodiscard]] bool isSerializableButton(const HistoryMessageMarkupButton &button) {
	using Type = HistoryMessageMarkupButton::Type;
	switch (button.type) {
	case Type::Url:
	case Type::CopyText:
	case Type::Disabled:
		return true;
	case Type::UserProfile:
		return button.data.toULongLong() != 0;
	default:
		return false;
	}
}

void pruneBlocks(not_null<Main::Session*> session, std::vector<Block> &blocks, const RichMedia &remap);

[[nodiscard]] bool prepareBlock(not_null<Main::Session*> session, Block &block, const RichMedia &remap) {
	if (!isSerializableKind(block.kind)) {
		return false;
	}

	const auto remapPhoto = [&](PhotoId &id, PhotoData *&photo)
	{
		const auto resolved = resolvePhoto(session, id, photo);
		const auto i = resolved ? remap.photos.find(resolved->id) : remap.photos.end();
		if (i == remap.photos.end()) {
			return false;
		}
		photo = i->second;
		id = i->second->id;
		return true;
	};
	const auto remapDocument = [&](DocumentId &id, DocumentData *&document)
	{
		const auto resolved = resolveDocument(session, id, document);
		const auto i = resolved ? remap.documents.find(resolved->id) : remap.documents.end();
		if (i == remap.documents.end()) {
			return false;
		}
		document = i->second;
		id = i->second->id;
		return true;
	};

	switch (block.kind) {
	case BlockKind::Photo:
		if (!remapPhoto(block.photoId, block.photo)) {
			return false;
		}
		break;
	case BlockKind::Video:
	case BlockKind::Audio:
	case BlockKind::File:
		if (!remapDocument(block.documentId, block.document)) {
			return false;
		}
		break;
	case BlockKind::ButtonRow: {
		auto &buttons = block.buttons;
		const auto removed = std::ranges::remove_if(buttons, [](
				const Iv::RichPage::Button &button) {
			return !isSerializableButton(button.button);
		});
		buttons.erase(removed.begin(), removed.end());
		if (buttons.empty()) {
			return false;
		}
		for (auto &button : buttons) {
			sanitizeRichText(button.text);
		}
		break;
	}
	case BlockKind::GroupedMedia: {
		auto &items = block.mediaItems;
		for (auto i = items.begin(); i != items.end();) {
			auto kept = false;
			if (i->kind == BlockKind::Photo) {
				kept = remapPhoto(i->photoId, i->photo);
			} else if (i->kind == BlockKind::Video) {
				kept = remapDocument(i->documentId, i->document);
			}
			i = kept ? (i + 1) : items.erase(i);
		}
		if (items.empty()) {
			return false;
		}
		break;
	}
	case BlockKind::Anchor:
		if (block.anchorId.isEmpty()) {
			return false;
		}
		break;
	case BlockKind::Quote:
		if (block.pullquote && !block.blocks.empty()) {
			return false;
		}
		break;
	case BlockKind::Code:
		if (!block.blocks.empty()) {
			return false;
		}
		break;
	case BlockKind::Map:
		if (block.zoom <= 0) {
			return false;
		}
		break;
	default:
		break;
	}

	sanitizeRichText(block.text);
	sanitizeRichText(block.caption);
	if (block.kind != BlockKind::Anchor) {
		block.anchorId = QString();
	}
	for (auto &row : block.tableRows) {
		for (auto &cell : row.cells) {
			sanitizeRichText(cell.text);
		}
	}

	pruneBlocks(session, block.blocks, remap);
	for (auto &item : block.listItems) {
		sanitizeRichText(item.text);
		item.anchorId = QString();
		pruneBlocks(session, item.blocks, remap);
	}
	return true;
}

void pruneBlocks(not_null<Main::Session*> session, std::vector<Block> &blocks, const RichMedia &remap) {
	auto write = blocks.begin();
	for (auto read = blocks.begin(); read != blocks.end(); ++read) {
		if (prepareBlock(session, *read, remap)) {
			if (write != read) {
				*write = std::move(*read);
			}
			++write;
		}
	}
	blocks.erase(write, blocks.end());
}

}


class RichOperation final : public Operation, public std::enable_shared_from_this<RichOperation> {
public:
    base::weak_ptr<Main::Session> session;
    FullMsgId itemId;
    PeerId peer;
    Iv::RichPage page;
    std::vector<std::pair<DocumentId, PhotoId>> media;
    std::vector<UploadedMedia> uploaded;
    std::shared_ptr<Operation> current;
    Fn<void(PreparedRichMessage)> done;
    bool alive = true;
    size_t index = 0;

    void cancel() override {
        alive = false;
        done = nullptr;
        if (const auto op = std::exchange(current, nullptr)) op->cancel();
    }

    void complete(PreparedRichMessage result = {}) {
        if (!alive) return;
        alive = false;
        auto callback = std::move(done);
        current.reset();
        if (callback) callback(std::move(result));
    }

    void next() {
        if (!alive) return;
        const auto strong = session.get();
        if (!strong) { complete(); return; }
        if (index == media.size()) {
            auto remap = RichMedia();
            for (size_t i = 0; i != media.size(); ++i) {
                if (uploaded[i].document) remap.documents.emplace(media[i].first, strong->data().document(uploaded[i].document));
                if (uploaded[i].photo) remap.photos.emplace(media[i].second, strong->data().photo(uploaded[i].photo));
            }
            pruneBlocks(strong, page.blocks, remap);
            if (page.blocks.empty()) { complete(); return; }
            const auto result = Iv::SerializeInputRichMessage(strong, page, Iv::SerializeInputRichMessageMode::FinalSubmit);
            if (result.status != Iv::SerializeInputRichMessageStatus::Success) { complete(); return; }
            complete({std::make_shared<const Iv::RichPage>(std::move(page)), result.value});
            return;
        }
        const auto self = shared_from_this();
        const auto [document, photo] = media[index];
        current = LoadMedia(strong, document, photo, itemId, [self, document, photo](QString path) {
            if (!self->alive) return;
            const auto session = self->session.get();
            if (!session || path.isEmpty()) { self->complete(); return; }
            auto force = false;
            auto display = QString();
            if (document) {
                const auto data = session->data().document(document);
                force = !(data->isVideoFile() || data->isGifv() || data->isSong() || data->isAudioFile() || data->isVoiceMessage());
                display = TriangleGramSync::documentFileName(data);
            }
            self->current = UploadMedia(session, self->peer, path,
                photo ? SendMediaType::Photo : SendMediaType::File, force, display,
                [self](UploadedMedia uploaded) {
                    if (!self->alive) return;
                    if (!uploaded.photo && !uploaded.document) { self->complete(); return; }
                    self->uploaded.push_back(uploaded);
                    ++self->index;
                    self->next();
                });
        });
    }
};

std::shared_ptr<Operation> PrepareRichMessage(
        not_null<Main::Session*> session,
        FullMsgId itemId,
        PeerId peer,
        Fn<void(PreparedRichMessage)> done) {
    const auto op = std::make_shared<RichOperation>();
    op->session = session;
    op->itemId = itemId;
    op->peer = peer;
    op->done = std::move(done);
    op->current = LoadRichPage(session, itemId, [op](std::shared_ptr<const Iv::RichPage> source) {
        if (!op->alive) return;
        const auto session = op->session.get();
        if (!session || !source) { op->complete(); return; }
        op->page = *source;
        op->page.part = false;
        op->page.views = 0;
        if (!session->premium() && Iv::RichPageUsesPremiumFormatting(op->page)) { op->complete(); return; }
        auto media = RichMedia();
        collectMedia(session, op->page.blocks, media);
        for (const auto &[id, value] : media.photos) op->media.emplace_back(DocumentId(), id);
        for (const auto &[id, value] : media.documents) op->media.emplace_back(id, PhotoId());
        op->next();
    });
    return op;
}

bool forwardRichMessage(
        not_null<Main::Session*> session,
        FullMsgId itemId,
        const Api::SendAction &action,
        Fn<bool()> cancelled) {
    const auto weak = base::make_weak(session);
    const auto peer = action.history->peer->id;
    const auto sendAs = action.options.sendAs ? action.options.sendAs->id : PeerId();
    auto options = action.options;
    options.sendAs = nullptr;
    const auto reply = action.replyTo;
    const auto clearDraft = action.clearDraft;
    const auto op = PrepareRichMessage(session, itemId, peer,
        [weak, peer, sendAs, options, reply, clearDraft, cancelled](PreparedRichMessage prepared) mutable {
            const auto session = weak.get();
            if (!session || !prepared.page || !prepared.serialized || (cancelled && cancelled())) return;
            auto action = Api::SendAction(session->data().history(peer), options);
            action.options.sendAs = sendAs ? session->data().peer(sendAs).get() : nullptr;
            action.replyTo = reply;
            action.clearDraft = clearDraft;
            session->api().sendRichMessage(std::move(prepared.page), *prepared.serialized, action);
        });
    return true;
}

}
