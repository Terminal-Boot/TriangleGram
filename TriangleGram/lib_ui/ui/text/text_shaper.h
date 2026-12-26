#pragma once

#include "base/bytes.h"
#include "ui/ui_fixed.h"
#include "ui/text/text.h"

#include <QtCore/QPointF>
#include <QtGui/QFont>

#include <cstddef>

class QPainter;

namespace Ui::Text {

class LineShaper;

struct Item {
	int position = 0;
	int length = 0;
	Fixed width;
	int ascent = 0;
	int descent = 0;
	int blockIndex = 0;
	uchar bidiLevel = 0;
	bool object = false;
	bool newline = false;

	[[nodiscard]] bool rtl() const {
		return (bidiLevel % 2) != 0;
	}
};

struct CharAttribute {
	bool graphemeBoundary : 1 = false;
	bool lineBreak : 1 = false;
	bool whiteSpace : 1 = false;
};

class ShapedItem final {
public:
	ShapedItem() = default;

	[[nodiscard]] explicit operator bool() const {
		return _shaper != nullptr;
	}

	[[nodiscard]] int length() const {
		return _length;
	}
	[[nodiscard]] bool rtl() const {
		return _rtl;
	}

	[[nodiscard]] Fixed width() const;
	[[nodiscard]] Fixed width(int fromOffset, int tillOffset) const;

	struct Hit {
		int offset = 0;
		bool after = false;
	};
	[[nodiscard]] Hit hitTest(
		Fixed x,
		int fromOffset,
		int tillOffset) const;

	[[nodiscard]] int clusterEnd(int offset, int tillOffset) const;

	[[nodiscard]] int cutEnd(int offset, int tillOffset) const;

	[[nodiscard]] bool invisibleAt(int offset) const;

	[[nodiscard]] Fixed rightBearingBefore(int offset) const;

	void draw(
		QPainter &p,
		QPointF at,
		int fromOffset,
		int tillOffset,
		const QFont &font) const;

private:
	friend class LineShaper;

	ShapedItem(
		not_null<LineShaper*> shaper,
		int index,
		int length,
		bool rtl,
		bytes::const_span view)
	: _shaper(shaper)
	, _index(index)
	, _length(length)
	, _rtl(rtl) {
		bytes::copy(_view, view);
	}

	LineShaper *_shaper = nullptr;
	int _index = 0;
	int _length = 0;
	bool _rtl = false;
	alignas(std::max_align_t) std::byte _view[96] = {};

};

class Paragraph final {
public:
	Paragraph();
	Paragraph(const Paragraph &other) = delete;
	Paragraph &operator=(const Paragraph &other) = delete;
	~Paragraph();

	void clear();
	[[nodiscard]] bool ready() const;
	void resolve(
		not_null<const String*> t,
		int position,
		int length,
		bool baseRtl,
		int blockIndexHint,
		int blockIndexLimit,
		qreal ratio = 1.);

	void elide(int position, int count, bool baseRtl);

private:
	friend class LineShaper;

	struct State;

	[[nodiscard]] State &state();
	[[nodiscard]] const State &state() const;

	alignas(std::max_align_t) std::byte _storage[16 * 1024 + 64];

};

class LineShaper final {
public:
	LineShaper(
		not_null<const String*> t,
		Paragraph &paragraph,
		int offset,
		const QString &text,
		int blockIndexHint = 0,
		int blockIndexLimit = -1);
	LineShaper(const LineShaper &other) = delete;
	LineShaper &operator=(const LineShaper &other) = delete;
	~LineShaper();

	[[nodiscard]] int findItem(int position) const;

	void shapeRange(
		int firstItem,
		int lastItem,
		bool withAttributes = false);

	[[nodiscard]] int itemCount() const;
	[[nodiscard]] Item item(int index) const;
	[[nodiscard]] CharAttribute attribute(int position) const;

	[[nodiscard]] gsl::span<const int> visualOrder() const;

	[[nodiscard]] int blockIndex(int position) const;

	[[nodiscard]] ShapedItem shape(int item);

private:
	friend class ShapedItem;

	struct Backend;

	[[nodiscard]] Backend &backend();
	[[nodiscard]] const Backend &backend() const;

	alignas(std::max_align_t) std::byte _storage[16 * 1024];

};

[[nodiscard]] QString FontPath(const QString &path);

}
