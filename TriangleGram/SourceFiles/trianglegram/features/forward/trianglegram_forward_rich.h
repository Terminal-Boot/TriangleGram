// Copyright @Radolyn, 2026
#pragma once

#include "api/api_common.h"
#include "trianglegram/features/forward/forward_operations.h"
#include "history/history_item.h"
#include "main/main_session.h"

namespace TriangleGramForward {

struct PreparedRichMessage {
    std::shared_ptr<const Iv::RichPage> page;
    std::optional<MTPInputRichMessage> serialized;
};

[[nodiscard]] std::shared_ptr<Operation> PrepareRichMessage(
    not_null<Main::Session*> session,
    FullMsgId itemId,
    PeerId peer,
    Fn<void(PreparedRichMessage)> done);

bool forwardRichMessage(
	not_null<Main::Session*> session,
	FullMsgId itemId,
	const Api::SendAction &action,
	Fn<bool()> cancelled = nullptr);

}
