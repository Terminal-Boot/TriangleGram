#pragma once

#include "ui/toast/toast.h"

class PeerData;

namespace Main {
class Session;
}

namespace ChatHelpers {

struct ForwardedMessagePhraseArgs final {
	size_t toCount = 0;
	bool singleMessage = false;
	PeerData *to1 = nullptr;
	PeerData *to2 = nullptr;
	bool toSelfWithPremiumIsEmpty = true;
};

[[nodiscard]] rpl::producer<TextWithEntities> ForwardedMessagePhrase(
	const ForwardedMessagePhraseArgs &args);

[[nodiscard]] QString ForwardedMessagePhraseIcon(
	const ForwardedMessagePhraseArgs &args);

[[nodiscard]] Ui::Toast::ClickHandlerFilter ForwardedToSavedMessagesFilter(
	not_null<Main::Session*> session);

}
