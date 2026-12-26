#pragma once

namespace Ui {

[[nodiscard]] int ComputeScrollTo(
	int toFrom,
	int toTill,
	int toMin,
	int toMax,
	int current,
	int size);

}
