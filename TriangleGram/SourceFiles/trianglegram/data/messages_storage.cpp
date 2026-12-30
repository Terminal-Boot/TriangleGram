// Copyright @Radolyn, 2026
#include "trianglegram/data/messages_storage.h"

#include "trianglegram/data/trianglegram_database.h"
#include "trianglegram/data/deleted_media.h"
#include "trianglegram/utils/trianglegram_mapper.h"
#include "trianglegram/utils/telegram_helpers.h"
#include "base/unixtime.h"
#include "data/data_forum_topic.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "main/main_session.h"
#include "trianglegram/trianglegram_settings.h"
#include "api/api_text_entities.h"
#include "data/data_user.h"
#include "base/weak_ptr.h"
#include "base/flat_map.h"
#include <crl/crl_async.h>
#include <crl/crl_on_main.h>

namespace TriangleGramMessages {

namespace {

constexpr auto kRestorePageSize = 128;

struct RestoreState {
	ID minId = -1;
	ID maxId = -1;
	bool loading = false;
	uint64 revision = 0;
	base::flat_map<MsgId, ID> archived;
};

base::flat_map<History*, std::shared_ptr<RestoreState>> restoreStates;

std::shared_ptr<RestoreState> RestoreStateFor(not_null<History*> history) {
	auto &state = restoreStates[history];
	if (!state) {
		state = std::make_shared<RestoreState>();
	}
	return state;
}

void InvalidateRestore(not_null<History*> history) {
	const auto i = restoreStates.find(history);
	if (i != restoreStates.end()) {
		++i->second->revision;
		i->second->loading = false;
		i->second->minId = -1;
		i->second->maxId = -1;
	}
}

void LoadDeletedPage(
		not_null<History*> history,
		std::shared_ptr<RestoreState> state,
		ID maxId) {
	const auto weak = base::make_weak(history.get());
	const auto userId = ID(history->session().userId().bare & PeerId::kChatTypeMask);
	const auto dialogId = getDialogIdFromPeer(history->peer);
	const auto minId = state->minId;
	const auto revision = state->revision;
	state->loading = true;
	crl::async([=] {
		auto messages = TriangleGramDatabase::getDeletedMessages(
			userId, dialogId, 0, minId, maxId, kRestorePageSize);
		crl::on_main([=, messages = std::move(messages)] {
			if (!weak) {
				return;
			}
			const auto i = restoreStates.find(weak.get());
			if (i == restoreStates.end()
				|| i->second != state
				|| state->revision != revision) {
				return;
			}
			state->loading = false;
			if (!TriangleGramSettings::getInstance().saveDeletedMessages()) {
				InvalidateRestore(weak.get());
				return;
			}
			for (const auto &message : messages) {
				const auto id = MsgId(message.messageId);
				if (!IsServerMsgId(id)) {
					continue;
				}
				auto item = weak->owner().message(weak->peer->id, id);
				if (!item) {
					const auto from = weak->owner().peerLoaded(PeerId(message.fromId));
					const auto sender = from ? from->id : (message.flags & 0x4000)
						? weak->peer->id : weak->peer->isUser()
						? (message.flags & 2 ? weak->session().userPeerId() : weak->peer->id)
						: PeerId(message.fromId);
					auto flags = MessageFlags();
					if (sender) {
						flags |= MessageFlag::HasFromId;
					}
					if (message.flags & 2) {
						flags |= MessageFlag::Outgoing;
					}
					if (message.flags & 0x4000) {
						flags |= MessageFlag::Post;
					}
					auto text = TextWithEntities{ QString::fromStdString(message.text) };
					if (!message.textEntities.empty()) {
						const auto entities = TriangleGramMapper::deserializeTextWithEntities(
							message.textEntities);
						text.entities = Api::EntitiesFromMTP(&weak->session(), entities.v);
					}
					item = weak->makeMessage({
						.id = id,
						.flags = flags,
						.from = sender,
						.replyTo = FullReplyTo{
							.messageId = message.replyMessageId
								? FullMsgId(message.replyPeerId
									? PeerId(message.replyPeerId) : weak->peer->id,
									MsgId(message.replyMessageId))
								: FullMsgId(),
							.topicRootId = MsgId(message.topicId),
						},
						.date = message.date,
						.groupedId = uint64(message.groupedId),
					}, text, storedDeletedMedia(message));
					item->setDeleted();
					item->markDeletedAnimated();
				}
				if (item->isDeleted()) {
					state->archived.emplace(id, message.topicId);
				}
			}
			weak->checkLocalMessages();
			weak->owner().notifyHistoryChangeDelayed(weak.get());
			if (state->revision == revision
				&& !state->loading
				&& messages.size() == kRestorePageSize
				&& messages.back().messageId > minId
				&& (!maxId || messages.back().messageId < maxId)) {
				LoadDeletedPage(weak.get(), state, messages.back().messageId);
			}
		});
	});
}

}

void requestDeletedMessagesRestore(not_null<History*> history) {
	const auto &settings = TriangleGramSettings::getInstance();
	if (!settings.saveDeletedMessages()
		|| (history->isEmpty() && (!history->loadedAtTop() || !history->loadedAtBottom()))) {
		return;
	}
	if (const auto user = history->peer->asUser(); user && user->isBot() && !settings.saveForBots()) {
		return;
	}
	const auto minId = history->loadedAtTop() ? ID(0) : std::max(ID(0), ID(history->minMsgId().bare) - 1);
	const auto maxId = history->loadedAtBottom() ? ID(0) : ID(history->maxMsgId().bare) + 1;
	auto state = RestoreStateFor(history);
	if (state->loading || (state->minId == minId && state->maxId == maxId)) {
		return;
	}
	++state->revision;
	state->minId = minId;
	state->maxId = maxId;
	LoadDeletedPage(history, std::move(state), maxId);
}

bool isStoredDeletedMessage(not_null<HistoryItem*> item) {
	const auto i = restoreStates.find(item->history().get());
	return i != restoreStates.end() && i->second->archived.contains(item->id);
}

void forgetDeletedMessagesRestore(History *history) {
	restoreStates.remove(history);
}


template<typename DerivedMessage>
std::vector<TriangleGramMessageBase> convertToBase(const std::vector<DerivedMessage> &messages) {
	std::vector<TriangleGramMessageBase> based;
	based.reserve(messages.size());
	for (const auto &msg : messages) {
		based.push_back(static_cast<TriangleGramMessageBase>(msg));
	}
	return based;
}

void map(not_null<HistoryItem*> item, TriangleGramMessageBase &message) {
	const ID userId = item->history()->owner().session().userId().bare & PeerId::kChatTypeMask;

	message.userId = userId;
	message.dialogId = getDialogIdFromPeer(item->history()->peer);
	message.groupedId = item->groupId().raw();
	message.peerId = item->history()->peer->id.value & PeerId::kChatTypeMask;
	message.fromId = item->from()->id.value;
	message.topicId = item->topicRootId().bare;
	message.messageId = item->id.bare;
	message.date = item->date();
	message.flags = TriangleGramMapper::mapItemFlagsToMTPFlags(item);

	if (const auto edited = item->Get<HistoryMessageEdited>()) {
		message.editDate = edited->date;
	} else {
		message.editDate = base::unixtime::now();
	}

	message.views = item->viewsCount();
	message.fwdFlags = 0;
	message.fwdFromId = 0;
	message.fwdDate = 0;
	if (const auto msgsigned = item->Get<HistoryMessageSigned>()) {
		message.postAuthor = msgsigned->author.toStdString();
	}
	message.replyFlags = 0;
	message.replyMessageId = 0;
	message.replyPeerId = 0;
	message.replyTopId = 0;
	message.replyForumTopic = false;
	if (const auto reply = item->Get<HistoryMessageReply>()) {
		const auto &fields = reply->fields();
		message.replyMessageId = fields.messageId.bare;
		message.replyPeerId = fields.externalPeerId.value;
		message.replyTopId = fields.topMessageId.bare;
		message.replyForumTopic = fields.topicPost;
	}
	message.entityCreateDate = base::unixtime::now();

	auto serializedText = TriangleGramMapper::serializeTextWithEntities(item);
	message.text = serializedText.first;
	message.textEntities = serializedText.second;

	message.mediaPath = "/";
	message.documentType = 0;
	if (const auto saved = item->Get<SavedDeletedMedia>()) {
		message.documentType = -1;
		message.documentSerialized = saved->serialized;
	}
}

void addEditedMessage(not_null<HistoryItem *> item) {
	EditedMessage message{};
	map(item, message);

	if (message.text.empty()) {
		return;
	}

	TriangleGramDatabase::addEditedMessage(message);
}

std::vector<TriangleGramMessageBase> getEditedMessages(not_null<HistoryItem*> item, ID minId, ID maxId, int totalLimit) {
	const ID userId = item->history()->owner().session().userId().bare & PeerId::kChatTypeMask;
	const auto dialogId = getDialogIdFromPeer(item->history()->peer);
	const auto msgId = item->id.bare;

	return convertToBase(TriangleGramDatabase::getEditedMessages(userId, dialogId, msgId, minId, maxId, totalLimit));
}

std::vector<TriangleGramMessageBase> getEditedMessages(ID userId, ID dialogId, ID messageId, ID minId, ID maxId, int totalLimit) {
	return convertToBase(TriangleGramDatabase::getEditedMessages(userId, dialogId, messageId, minId, maxId, totalLimit));
}

std::vector<TriangleGramMessageBase> getDeletedMessages(ID userId, ID dialogId, ID topicId, ID minId, ID maxId, int totalLimit, const QString &searchQuery) {
	return convertToBase(TriangleGramDatabase::getDeletedMessages(userId, dialogId, topicId, minId, maxId, totalLimit, searchQuery.toStdString()));
}

bool hasRevisions(not_null<HistoryItem*> item) {
	const ID userId = item->history()->owner().session().userId().bare & PeerId::kChatTypeMask;
	const auto dialogId = getDialogIdFromPeer(item->history()->peer);
	const auto msgId = item->id.bare;

	return TriangleGramDatabase::hasRevisions(userId, dialogId, msgId);
}

void addDeletedMessage(not_null<HistoryItem*> item) {
	DeletedMessage message{};
	map(item, message);

	if (message.text.empty() && message.documentSerialized.empty()) {
		return;
	}

	TriangleGramDatabase::addDeletedMessage(message);
	RestoreStateFor(item->history())->archived.emplace(item->id, message.topicId);
}

std::vector<TriangleGramMessageBase>
getDeletedMessages(not_null<PeerData*> peer, ID topicId, ID minId, ID maxId, int totalLimit, const QString &searchQuery) {
	const ID userId = peer->session().userId().bare & PeerId::kChatTypeMask;
	return convertToBase(
		TriangleGramDatabase::getDeletedMessages(userId, getDialogIdFromPeer(peer), topicId, minId, maxId, totalLimit, searchQuery.toStdString()));
}

bool hasDeletedMessages(not_null<PeerData*> peer, ID topicId) {
	const ID userId = peer->session().userId().bare & PeerId::kChatTypeMask;
	return TriangleGramDatabase::hasDeletedMessages(userId, getDialogIdFromPeer(peer), topicId);
}

void removeDeletedMessage(not_null<HistoryItem*> item) {
	const auto peer = item->history()->peer;
	const ID userId = peer->session().userId().bare & PeerId::kChatTypeMask;
	TriangleGramDatabase::removeDeletedMessage(userId, getDialogIdFromPeer(peer), item->id.bare);
	const auto history = item->history();
	InvalidateRestore(history);
	RestoreStateFor(history)->archived.remove(item->id);
}

void clearDeletedMessages(not_null<PeerData*> peer, ID topicId) {
	const ID userId = peer->session().userId().bare & PeerId::kChatTypeMask;
	TriangleGramDatabase::clearDeletedMessages(userId, getDialogIdFromPeer(peer), topicId);
	if (const auto history = peer->owner().historyLoaded(peer)) {
		InvalidateRestore(history);
		auto state = RestoreStateFor(history);
		for (auto i = state->archived.begin(); i != state->archived.end();) {
			if (!topicId || i->second == topicId) {
				i = state->archived.erase(i);
			} else {
				++i;
			}
		}
	}
}

}
