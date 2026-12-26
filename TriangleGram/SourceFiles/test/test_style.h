#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>
#include <QtGui/QColor>

#include <vector>

namespace Test {


inline constexpr auto kStyleColorTolerance = 0;

struct StyleSample {
	QString label;
	QColor color;
	quintptr token = 0;
	bool identity = false;
};

using StyleProbe = Fn<std::vector<StyleSample>()>;

[[nodiscard]] bool StyleSettled(
	const QString &name,
	const StyleProbe &probe,
	crl::time stableFor,
	crl::time deadline,
	int colorTolerance = kStyleColorTolerance);

class StyleBaseline final {
public:
	void add(const QString &label, QColor color);
	void addIdentity(const QString &label, quintptr token);

	void assertHolds(
		const QString &name,
		const StyleProbe &probe,
		int colorTolerance = kStyleColorTolerance) const;

	[[nodiscard]] bool empty() const;

private:
	std::vector<StyleSample> _values;

};

}
