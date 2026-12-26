#pragma once

class QByteArray;

namespace Images {

[[nodiscard]] QByteArray SanitizeSvg(const QByteArray &bytes);

}
