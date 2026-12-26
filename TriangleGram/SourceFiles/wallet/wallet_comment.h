#pragma once

#include "base/weak_ptr.h"
#include "wallet/wallet_session.h"

struct TextWithEntities;

namespace Main {
class SessionShow;
}

namespace Wallet {

[[nodiscard]] TextWithEntities TransferCommentCover(const TransferItem &item);

class TransferComment final : public base::has_weak_ptr {
public:
	TransferComment(
		not_null<Main::Session*> session,
		TransferItem target,
		Fn<bool()> originCurrent);
	~TransferComment();

	void activate(std::shared_ptr<Main::SessionShow> show);
	void reset();
	[[nodiscard]] bool pending() const;
	[[nodiscard]] const std::optional<QString> &plaintext() const;
	[[nodiscard]] rpl::producer<> changes() const;

private:
	[[nodiscard]] bool originCurrent() const;
	[[nodiscard]] bool attemptCurrent(uint64 revision) const;
	[[nodiscard]] bool targetIsForeign() const;
	void activateAttempt(std::shared_ptr<Main::SessionShow> show);
	void validate();
	void resolveWallet(std::shared_ptr<Main::SessionShow> show);
	void stopResolving();
	void finish(
		uint64 revision,
		std::shared_ptr<Main::SessionShow> show,
		CommentDecryptResult result);
	void clear();

	base::weak_ptr<Main::Session> _session;
	const TransferItem _target;
	const Fn<bool()> _originCurrent;
	std::shared_ptr<CommentScope> _scope;
	Fn<void()> _closeBusy;
	std::optional<QString> _plaintext;
	rpl::event_stream<> _changes;
	uint64 _revision = 0;
	int _resolveAttempts = 0;
	bool _pending = false;
	bool _resolving = false;
	rpl::lifetime _resolve;
	rpl::lifetime _attempt;
	rpl::lifetime _lifetime;

};

}
