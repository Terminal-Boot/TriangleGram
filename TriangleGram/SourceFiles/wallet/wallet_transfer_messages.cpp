#include "wallet/wallet_transfer_messages.h"

#include "base/unixtime.h"
#include "data/components/promo_suggestions.h"
#include "data/components/top_peers.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "main/main_session.h"
#include "wallet/wallet_address.h"
#include "wallet/wallet_session.h"

namespace Wallet {
namespace {

[[nodiscard]] bool SameTransfer(
		not_null<HistoryItem*> item,
		const MTPDmessageActionGramTransfer &action,
		const QString &servedAddress) {
	const auto transfer = item->Get<HistoryServiceGramTransfer>();
	if (!transfer
		|| transfer->amount != action.vamount().v
		|| transfer->commentEncrypted != action.is_comment_encrypted()
		|| CanonicalAddress(transfer->peerAddress) != servedAddress) {
		return false;
	}
	return transfer->commentEncrypted
		|| (transfer->comment == qs(action.vcomment().value_or_empty()));
}

}

TransferMessages::TransferMessages(not_null<Main::Session*> session)
: _session(session) {
	_session->data().itemIdChanged(
	) | rpl::on_next([=](Data::Session::IdChange change) {
		for (auto &entry : _entries) {
			if (entry.id.peer == change.newId.peer
				&& entry.id.msg == change.oldId) {
				entry.id = change.newId;
				break;
			}
		}
	}, _lifetime);

	_session->data().newItemAdded(
	) | rpl::filter([=](not_null<HistoryItem*> item) {
		return item->Has<HistoryServiceGramTransfer>()
			&& !IsClientMsgId(item->id)
			&& !_session->promoSuggestions().current(
				Data::PromoSuggestions::SugWalletFirstIncomingTransfer());
	}) | rpl::on_next([=] {
		_session->promoSuggestions().invalidate();
	}, _lifetime);
}

FullMsgId TransferMessages::create(const SendArgs &args, uint64 randomId) {
	if (_entries.empty()) {
		_settled.clear();
	}
	const auto user = args.userId
		? _session->data().userLoaded(args.userId)
		: nullptr;
	if (!user) {
		return {};
	}
	const auto history = _session->data().history(user);
	const auto lastServed = history->lastServerMessage();
	const auto floor = std::max(
		history->maxMsgId(),
		lastServed ? lastServed->id : MsgId(0));
	const auto localId = _session->data().nextLocalMessageId();
	const auto address = FormatFriendly(args.destination, args.bounce);
	const auto encrypted = !args.comment.text.isEmpty()
		&& !args.comment.isPublic;
	const auto commentText = args.comment.text;
	using Flag = MTPDmessageService::Flag;
	using ActionFlag = MTPDmessageActionGramTransfer::Flag;
	auto actionFlags = MTPDmessageActionGramTransfer::Flags();
	if (!commentText.isEmpty()) {
		actionFlags |= ActionFlag::f_comment;
	}
	if (encrypted) {
		actionFlags |= ActionFlag::f_comment_encrypted;
	}
	const auto message = MTP_messageService(
		MTP_flags(Flag::f_out | Flag::f_from_id),
		MTP_int(0),
		peerToMTP(_session->userPeerId()),
		peerToMTP(user->id),
		MTPPeer(),
		MTPMessageReplyHeader(),
		MTP_int(base::unixtime::now()),
		MTP_messageActionGramTransfer(
			MTP_flags(actionFlags),
			MTP_long(args.amountNano),
			MTP_string(address),
			MTP_string(QString()),
			commentText.isEmpty() ? MTPstring() : MTP_string(commentText),
			MTPstring()),
		MTPMessageReactions(),
		MTPint());
	const auto item = history->makeMessage(
		localId,
		message.c_messageService(),
		MessageFlag::Local | MessageFlag::BeingSent);
	history->addNewLocalMessage(item);
	_session->data().registerMessageRandomId(randomId, item->fullId());
	_entries.push_back({ item->fullId(), randomId, floor });
	return item->fullId();
}

std::vector<TransferMessages::Entry>::iterator TransferMessages::forget(
		std::vector<Entry>::iterator i) {
	_session->data().unregisterMessageRandomId(i->randomId);
	return _entries.erase(i);
}

void TransferMessages::settle(
		not_null<HistoryItem*> item,
		MsgId id,
		const MTPDmessageService &data) {
	_settled.emplace(item->history()->peer->id, id);
	if (IsClientMsgId(item->id)) {
		item->setRealId(id);
		_session->topPeers().increment(item->history()->peer, item->date());
	}
	item->applyEdition(data);
	item->addToMessagesIndex();
}

HistoryItem *TransferMessages::forgetSending(FullMsgId id) {
	const auto i = ranges::find(_entries, id, &Entry::id);
	if (i == end(_entries)) {
		return nullptr;
	}
	forget(i);
	const auto item = _session->data().message(id);
	return (item && item->isSending() && IsClientMsgId(item->id))
		? item
		: nullptr;
}

void TransferMessages::dropSending(FullMsgId id) {
	if (const auto item = forgetSending(id)) {
		item->destroy();
	}
}

void TransferMessages::failSending(
		FullMsgId id,
		const QString &reason) {
	if (const auto item = forgetSending(id)) {
		if (const auto transfer = item->Get<HistoryServiceGramTransfer>()) {
			transfer->failReason = reason;
		}
		item->sendFailed();
		auto &owner = _session->data();
		owner.requestItemViewRefresh(item);
		owner.sendHistoryChangeNotifications();
	}
}

bool TransferMessages::refusePairing(
		not_null<HistoryItem*> item,
		MsgId newId) {
	const auto i = ranges::find(_entries, item->fullId(), &Entry::id);
	if (i == end(_entries)) {
		return false;
	}
	const auto served = FullMsgId(i->id.peer, newId);
	if (!_session->data().message(served)) {
		return false;
	} else if (!_settled.contains(served)) {
		dropSending(i->id);
	}
	return true;
}

HistoryItem *TransferMessages::adopt(
		not_null<History*> history,
		MsgId id,
		const MTPDmessageService &data) {
	if (_entries.empty()
		|| data.vaction().type() != mtpc_messageActionGramTransfer
		|| !data.is_out()) {
		return nullptr;
	}
	const auto peerId = history->peer->id;
	const auto served = FullMsgId(peerId, id);
	for (auto i = begin(_entries); i != end(_entries);) {
		const auto item = _session->data().message(i->id);
		if (!item) {
			i = forget(i);
		} else if (i->id != served) {
			++i;
		} else {
			forget(i);
			settle(item, id, data);
			return item;
		}
	}
	if (_session->data().message(served)) {
		return nullptr;
	}
	const auto &action = data.vaction().c_messageActionGramTransfer();
	const auto servedAddress = CanonicalAddress(qs(action.vpeer_address()));
	if (servedAddress.isEmpty()) {
		return nullptr;
	}
	for (auto i = begin(_entries); i != end(_entries); ++i) {
		if (i->id.peer != peerId || id <= i->floor) {
			continue;
		}
		const auto item = _session->data().message(i->id);
		if (!item
			|| !item->isSending()
			|| !IsClientMsgId(item->id)
			|| !SameTransfer(item, action, servedAddress)) {
			continue;
		}
		forget(i);
		settle(item, id, data);
		return item;
	}
	return nullptr;
}

}
