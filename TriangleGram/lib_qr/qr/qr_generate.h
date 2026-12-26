#pragma once

#include <QtGui/QImage>
#include <QtGui/QColor>
#include <QtCore/QString>

#include <vector>

namespace Qr {

enum class Redundancy {
	Low,
	Medium,
	Quartile,
	High,

	Default = Medium
};

struct Data {
	int size = 0;
	Redundancy redundancy = Redundancy::Default;
	std::vector<bool> values;
};

[[nodiscard]] Data Encode(
	const QString &text,
	Redundancy redundancy = Redundancy::Default);
[[nodiscard]] QImage Generate(
	const Data &data,
	int pixel,
	QColor fg = Qt::black,
	QColor bg = Qt::transparent);
[[nodiscard]] int ReplaceSize(const Data &data, int pixel);
[[nodiscard]] QImage ReplaceCenter(QImage qr, const QImage &center);

}
