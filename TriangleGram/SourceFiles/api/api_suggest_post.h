#pragma once

class ClickHandler;

namespace Main {
class SessionShow;
}

namespace Api {

[[nodiscard]] std::shared_ptr<ClickHandler> AcceptClickHandler(
	not_null<HistoryItem*> item);
[[nodiscard]] std::shared_ptr<ClickHandler> DeclineClickHandler(
	not_null<HistoryItem*> item);
[[nodiscard]] std::shared_ptr<ClickHandler> SuggestChangesClickHandler(
	not_null<HistoryItem*> item);

void AddOfferToMessage(
	std::shared_ptr<Main::SessionShow> show,
	FullMsgId itemId);

}
