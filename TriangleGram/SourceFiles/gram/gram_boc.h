#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

#include <optional>

namespace Gram {

[[nodiscard]] QString BreakRotationSignature(const QString &bocBase64);

[[nodiscard]] std::optional<QString> TextCommentFromBoc(
	const QString &bocBase64);

[[nodiscard]] QString NftTransferNewOwner(const QString &bocBase64);

}
