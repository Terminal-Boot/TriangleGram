#pragma once

class Painter;

class PeerListSectionHeaders final {
public:
	void rebuild(int count, int rowHeight, Fn<QString(int index)> section);
	void clear();

	[[nodiscard]] bool empty() const {
		return !_count;
	}
	[[nodiscard]] int total() const {
		return _total;
	}

	[[nodiscard]] bool hasHeader(int index) const;

	[[nodiscard]] int contentTop(int index) const;

	[[nodiscard]] int fullHeight() const;

	[[nodiscard]] int firstRowEndingAfter(int y) const;

	[[nodiscard]] int rowFromY(int y) const;

	void paint(Painter &p, int outerWidth, const QString &text) const;

private:
	std::vector<int> _prefix;
	int _total = 0;
	int _count = 0;
	int _rowHeight = 0;

};
