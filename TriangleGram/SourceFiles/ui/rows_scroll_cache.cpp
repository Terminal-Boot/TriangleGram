#include "ui/rows_scroll_cache.h"

namespace Ui {
namespace {

constexpr auto kStopTimeout = crl::time(120);

}

RowsScrollCache::RowsScrollCache(Fn<void()> stopped) {
	_stopTimer.setCallback([=] {
		_scrolling = false;
		clear();
		stopped();
	});
}

void RowsScrollCache::markScrolling() {
	_scrolling = true;
	_stopTimer.callOnce(kStopTimeout);
}

void RowsScrollCache::invalidate(uint64 rowId) {
	_images.remove(rowId);
}

void RowsScrollCache::clear() {
	_images.clear();
}

}
