#pragma once

#include "base/screen_reader_state.h"

namespace base::Platform {

class MacScreenReaderState final : public ScreenReaderState {
public:
	MacScreenReaderState();
	~MacScreenReaderState() override;

	bool active() const override;
	rpl::producer<bool> activeValue() const override;

private:
	rpl::variable<bool> _isActive;

};

}
