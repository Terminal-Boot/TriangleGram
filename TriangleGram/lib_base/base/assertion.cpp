#include "base/assertion.h"

#include "base/integration.h"

namespace base::assertion {

void log(const char *message, const char *file, int line) {
	if (Integration::Exists()) {
		const auto info = message
			+ QString(' ')
			+ file
			+ ':'
			+ QString::number(line);
		Integration::Instance().logAssertionViolation(info);
	}
}

}
