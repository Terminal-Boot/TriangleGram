#pragma once

#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "ui/rp_widget.h"

namespace style {
struct RecordBar;
}

namespace Lottie {
class Icon;
}

namespace Ui::Paint {
class Blobs;
}

namespace HistoryView::Controls {

class VoiceRecordButton final : public Ui::AbstractButton {
public:
	VoiceRecordButton(
		not_null<Ui::RpWidget*> parent,
		const style::RecordBar &st);
	~VoiceRecordButton();

	enum class Type {
		Send,
		Record,
		Round,
	};

	void setType(Type state);

	void requestPaintColor(float64 progress);
	void requestPaintProgress(float64 progress);
	void requestPaintLevel(quint16 level);

	[[nodiscard]] rpl::producer<bool> actives() const;
	[[nodiscard]] rpl::producer<> clicks() const;

	[[nodiscard]] bool inCircle(const QPoint &localPos) const;

private:
	void init();
	void initVoiceRoundIcon(int index);

	std::unique_ptr<Ui::Paint::Blobs> _blobs;
	std::array<std::unique_ptr<Lottie::Icon>, 2> _voiceRoundIcons;

	crl::time _lastUpdateTime = 0;
	crl::time _blobsHideLastTime = 0;
	const int _center;

	rpl::variable<float64> _showProgress = 0.;
	float64 _colorProgress = 0.;
	rpl::variable<Type> _state = Type::Record;

	Ui::Animations::Basic _animation;
	Ui::Animations::Simple _stateChangedAnimation;
};

}
