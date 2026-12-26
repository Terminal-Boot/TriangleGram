#pragma once

#include "base/object_ptr.h"
#include "base/unique_qptr.h"
#include "base/weak_ptr.h"
#include "ui/platform/ui_platform_utility.h"
#include "ui/layers/layer_widget.h"

#include <QtCore/QRect>
#include <QtCore/QSize>

#include <optional>
#include <vector>

namespace anim {
enum class type : uchar;
}

namespace Ui {

class BoxContent;
class BoxLayerWidget;
class SeparatePanel;

class StandaloneLayerStack final
	: public LayerStackDelegate
	, public base::has_weak_ptr {
public:
	StandaloneLayerStack();
	~StandaloneLayerStack();

	void showBox(
		object_ptr<BoxContent> box,
		LayerOptions options,
		anim::type animated) override;
	void hideLayers(anim::type animated) override;
	void setAnchor(
		std::optional<QSize> outerSize,
		Platform::ForeignParent transientParent);
	ShowFactory showFactory() override;
	std::optional<QSize> layerOuterSize() override;
	bool centerWithinOuter() override {
		return false;
	}
	bool dragByTitle() override {
		return true;
	}

	[[nodiscard]] QWidget *currentPanel() const;

	[[nodiscard]] rpl::producer<> boxAdded() const {
		return _boxAdded.events();
	}
	[[nodiscard]] rpl::producer<> boxClosed() const {
		return _boxClosed.events();
	}

private:
	struct Entry {
		base::unique_qptr<SeparatePanel> panel;
		BoxLayerWidget *box = nullptr;
	};

	void closeEntry(SeparatePanel *panel);
	void hidePanel(base::unique_qptr<SeparatePanel> panel);

	std::vector<Entry> _entries;
	std::optional<QSize> _anchorOuterSize;
	Platform::ForeignParent _transientParent;
	rpl::event_stream<> _boxAdded;
	rpl::event_stream<> _boxClosed;
	std::vector<base::unique_qptr<SeparatePanel>> _closing;

};

}
