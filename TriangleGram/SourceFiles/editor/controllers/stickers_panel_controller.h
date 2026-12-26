#pragma once

#include "base/unique_qptr.h"

namespace ChatHelpers {
class TabbedPanel;
class Show;
}

namespace Ui {
class RpWidget;
}

namespace Editor {

class StickersPanelController final {
public:
	enum class ShowRequest {
		ToggleAnimated,
		ShowAnimated,
		HideAnimated,
		HideFast,
	};

	StickersPanelController(
		not_null<Ui::RpWidget*> panelContainer,
		std::shared_ptr<ChatHelpers::Show> show,
		bool withAudio);

	[[nodiscard]] auto stickerChosen() const
	-> rpl::producer<not_null<DocumentData*>>;
	[[nodiscard]] rpl::producer<> photoRequests() const;
	[[nodiscard]] rpl::producer<> audioRequests() const;
	[[nodiscard]] rpl::producer<> linkRequests() const;
	[[nodiscard]] rpl::producer<bool> panelShown() const;

	void setShowRequestChanges(rpl::producer<ShowRequest> &&showRequest);
	void setMoveRequestChanges(rpl::producer<QPoint> &&moveRequest);

private:
	const base::unique_qptr<ChatHelpers::TabbedPanel> _stickersPanel;

};

}
