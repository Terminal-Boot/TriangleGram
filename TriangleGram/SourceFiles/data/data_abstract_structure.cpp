#include "data/data_abstract_structure.h"

#include "base/never_freed_pointer.h"

namespace Data {
namespace {

using DataStructures = OrderedSet<AbstractStructure**>;
base::NeverFreedPointer<DataStructures> structures;

}

namespace internal {

void registerAbstractStructure(AbstractStructure **p) {
	structures.createIfNull();
	structures->insert(p);
}

}

void clearGlobalStructures() {
	if (!structures) return;
	for (auto &p : *structures) {
		delete (*p);
		*p = nullptr;
	}
	structures.clear();
}

}
