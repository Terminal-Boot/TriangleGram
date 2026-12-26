#pragma once

#ifndef TDESKTOP_DISABLE_SPELLCHECK

#include "ui/layers/box_content.h"

namespace Main {
class Session;
}

namespace Ui {

class ManageDictionariesBox : public Ui::BoxContent {
public:
	ManageDictionariesBox(QWidget*, not_null<Main::Session*> session);

protected:
	void prepare() override;
	void setInnerFocus() override;

private:
	const not_null<Main::Session*> _session;
	Fn<void()> _setInnerFocus;

};

}

#endif
