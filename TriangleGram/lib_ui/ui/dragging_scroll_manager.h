#pragma once

namespace base {
class Timer;
}

namespace Ui {

class DraggingScrollManager final {
public:
	DraggingScrollManager();

	void checkDeltaScroll(int delta);
	void checkDeltaScroll(const QPoint &point, int top, int bottom);
	void cancel();

	[[nodiscard]] rpl::producer<int> scrolls() const;

private:
	void scrollByTimer();

	std::unique_ptr<base::Timer> _timer;
	int _delta = 0;
	rpl::event_stream<int> _scrolls;

};

}
