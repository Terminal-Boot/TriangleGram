#include "trianglegram/ui/bitmap_cache.h"
#include "trianglegram/ui/scroll_backdrop.h"
#include "ui/rows_scroll_cache.h"

#include <rpl/rpl.h>
#include <QtCore/QCoreApplication>
#include <QtCore/QEventLoop>
#include <QtCore/QTimer>
#include <cstdio>
#include <cstdlib>

namespace {

void Check(bool ok, const char *what) {
	if (!ok) {
		std::fprintf(stderr, "Failed: %s\n", what);
		std::exit(1);
	}
}

void TestConsumers() {
	auto values = rpl::event_stream<int, int>();
	auto sum = 0;
	auto errors = 0;
	auto done = 0;
	auto lifetime = rpl::lifetime();
	for (auto i = 0; i != 2; ++i) {
		values.events().start(
			[&](int value) { sum += value; },
			[&](int error) { errors += error; },
			[&] { ++done; },
			lifetime);
	}
	values.fire_copy(2);
	values.fire(3);
	values.fire_error(7);
	values.fire_done();
	Check(sum == 10 && errors == 14 && done == 0, "fan-out and errors");

	auto single = rpl::event_stream<int>();
	auto held = std::make_shared<int>(4);
	const auto weak = std::weak_ptr<int>(held);
	auto cancel = rpl::lifetime();
	single.events(
	) | rpl::map([](int v) { return v * 2; }
	) | rpl::on_next([&, held](int v) {
		cancel.destroy();
		sum += *held + v;
	}, cancel);
	held.reset();
	single.fire(1);
	single.fire(2);
	Check(sum == 16 && weak.expired(), "unsubscribe inside callback");
	single.events() | rpl::on_done([&] { ++done; }, lifetime);
	single.fire_done();
	single.fire_done();
	Check(done == 1, "completion exactly once");
}

void TestBitmaps() {
	auto cache = TriangleGram::BitmapCache();
	auto source = QImage(512, 512, QImage::Format_ARGB32_Premultiplied);
	source.fill(Qt::red);
	cache.put(1, source);
	cache.copy(1, 2);
	auto copy = cache.get(2);
	Check(copy.constBits() == source.constBits(), "shared pixels on copy");
	copy.fill(Qt::green);
	cache.put(2, copy);
	Check(cache.get(1).pixel(0, 0) == qRgb(255, 0, 0), "copy on write");
	auto count = 0;
	const auto filter = [&](const QImage &image, quint32, quint32) {
		++count;
		return image.copy();
	};
	const auto tint = [&](quint32 key) {
		return cache.tinted(cache.get(1), key, 0, filter);
	};
	Check(!tint(1).isNull() && !tint(1).isNull() && count == 1, "tint reuse");
	for (auto i = 2; i <= 16; ++i) {
		(void)tint(i);
	}
	(void)tint(1);
	(void)tint(17);
	(void)tint(1);
	(void)tint(2);
	Check(count == 18, "16 MiB tint budget and LRU order");
	cache.put(1, copy);
	Check(tint(1).pixel(0, 0) == qRgb(0, 255, 0), "reused bitmap id");
	cache.remove(1);
	Check(cache.get(1).isNull() && !cache.get(2).isNull(), "recycle one handle");
	for (auto i = 0; i != 1024; ++i) {
		cache.put(10 + i, source);
	}
	cache.put(-1000001, source);
	Check(!cache.get(-1000001).isNull(), "new media viewer handle");
}

void TestScrollBackdrop() {
	auto top = 0;
	auto seen = -1;
	auto count = 0;
	auto loop = QEventLoop();
	auto updates = TriangleGram::ScrollBackdrop([&] {
		seen = top;
		if (++count == 2) {
			loop.quit();
		}
	});
	updates.request();
	Check(seen == 0 && count == 1, "first backdrop is immediate");
	for (auto i = 1; i <= 120; ++i) {
		top = i;
		updates.request();
	}
	Check(count == 1, "burst coalesced");
	auto other = 0;
	{
		auto second = TriangleGram::ScrollBackdrop([&] { ++other; });
		second.request();
		second.request();
		Check(other == 1, "independent chat refresh");
	}
	QTimer::singleShot(1000, &loop, &QEventLoop::quit);
	loop.exec();
	Check(seen == 120 && count == 2, "latest scroll position painted");
	auto settle = QEventLoop();
	QTimer::singleShot(80, &settle, &QEventLoop::quit);
	settle.exec();
	Check(count == 2 && other == 1, "no idle or destroyed chat updates");
	updates.request();
	Check(count == 3, "new scroll after idle");
}

void TestRows() {
	auto stopped = false;
	auto rows = Ui::RowsScrollCache([&] { stopped = true; });
	auto output = QImage(512, 512, QImage::Format_RGB32);
	auto painter = QPainter(&output);
	const auto add = [&](int id) {
		rows.paintRow(painter, id, output.size(), 1, [](QImage &image) {
			image.fill(Qt::blue);
		});
	};
	const auto hit = [&](int id) {
		return rows.paintCached(painter, id, output.size(), 1);
	};
	rows.markScrolling();
	for (auto i = 0; i != 24; ++i) {
		add(i);
	}
	Check(hit(0), "row reuse");
	add(24);
	Check(hit(0) && !hit(1) && hit(24), "row LRU after overflow");
	Check(!rows.paintCached(painter, 0, output.size(), 2), "scale change");
	Check(!rows.paintCached(painter, 0, QSize(64, 64), 1), "resize");
	rows.invalidate(0);
	Check(!hit(0), "row invalidation");
	auto loop = QEventLoop();
	QTimer::singleShot(300, &loop, &QEventLoop::quit);
	loop.exec();
	Check(stopped && !rows.scrolling() && !hit(24), "release after scrolling");
}

}

int main(int argc, char **argv) {
	QCoreApplication app(argc, argv);
	TestConsumers();
	TestBitmaps();
	TestRows();
	TestScrollBackdrop();
	std::puts("Consumers, bitmaps, scroll cache and backdrops passed.");
}
