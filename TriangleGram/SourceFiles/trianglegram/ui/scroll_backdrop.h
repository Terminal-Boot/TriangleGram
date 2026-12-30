#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <functional>

namespace TriangleGram {

class ScrollBackdrop final {
public:
	explicit ScrollBackdrop(std::function<void()> repaint)
	: _repaint(std::move(repaint)) {
		_timer.setSingleShot(true);
		_timer.setTimerType(Qt::PreciseTimer);
		QObject::connect(&_timer, &QTimer::timeout, &_timer, [this] {
			refresh();
		});
	}

	void request() {
		if (_timer.isActive()) {
			return;
		}
		const auto elapsed = _last.isValid() ? _last.elapsed() : kInterval;
		if (elapsed >= kInterval) {
			refresh();
		} else {
			_timer.start(int(kInterval - elapsed));
		}
	}

private:
	void refresh() {
		_last.start();
		_repaint();
	}

	static constexpr int kInterval = 33;
	QTimer _timer;
	QElapsedTimer _last;
	std::function<void()> _repaint;
};

}
