#include "base/bytes.h"

#include "base/random.h"

namespace bytes {

void set_random(span destination) {
	if (!destination.empty()) {
		base::RandomFill(destination.data(), destination.size());
	}
}

}
