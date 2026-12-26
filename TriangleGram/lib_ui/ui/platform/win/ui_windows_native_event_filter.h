#pragma once

#include <Windows.h>

namespace Ui {
class RpWidget;
}

namespace Ui::Platform {

class NativeEventFilter {
public:
	explicit NativeEventFilter(not_null<RpWidget*> that);
	virtual ~NativeEventFilter();

	virtual bool filterNativeEvent(
		UINT msg,
		WPARAM wParam,
		LPARAM lParam,
		LRESULT *result) = 0;

private:
	class FilterSingleton;
	friend class FilterSingleton;

	[[nodiscard]] static not_null<FilterSingleton*> Singleton();
	HWND _hwnd = nullptr;

};

}
