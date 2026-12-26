#pragma once

#include <QtCore/QByteArray>

namespace Core::Updates {


[[nodiscard]] QByteArray RootPublicKeyPem();
[[nodiscard]] QByteArray EmbeddedManifest();
[[nodiscard]] QByteArray EmbeddedManifestSignature();

}
