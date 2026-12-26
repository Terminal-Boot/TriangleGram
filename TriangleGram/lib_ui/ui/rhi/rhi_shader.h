#pragma once

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0) && !defined DESKTOP_APP_DISABLE_PRIVATE_QT_API

#include <rhi/qshader.h>

namespace Ui::Rhi {

[[nodiscard]] QShader ShaderFromFile(const QString &path);

}

#endif
