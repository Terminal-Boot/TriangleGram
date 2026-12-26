#include "spellcheck/spellcheck_value.h"

namespace ph {

phrase lng_spellchecker_submenu = "Spelling";
phrase lng_spellchecker_add = "Add to Dictionary";
phrase lng_spellchecker_remove = "Remove from Dictionary";
phrase lng_spellchecker_ignore = "Ignore word";

}

namespace Spellchecker {
namespace {

QString WorkingDir = QString();

}

QString WorkingDirPath() {
	return WorkingDir;
}

void SetWorkingDirPath(const QString &path) {
	WorkingDir = path;
}

}
