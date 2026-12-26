#pragma once

#include <QtCore/QString>
#include "codegen/common/cpp_file.h"

namespace codegen {
namespace lang {

bool WriteSubsets(
	const QString &genPath,
	const QString &sourcesPath,
	const common::ProjectInfo &project);

}
}
