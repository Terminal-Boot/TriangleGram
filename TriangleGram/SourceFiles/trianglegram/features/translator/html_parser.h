// Copyright @Radolyn, 2026
#pragma once

#include "ui/text/text_entity.h"

#include <QtCore/QString>

namespace TriangleGram::Translator::Html {

[[nodiscard]] QString entitiesToHtml(const TextWithEntities &text);
[[nodiscard]] TextWithEntities htmlToEntities(const QString &text);

}