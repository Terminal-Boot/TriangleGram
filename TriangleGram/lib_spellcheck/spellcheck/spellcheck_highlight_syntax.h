#pragma once

#include "ui/text/text_entity.h"

namespace Spellchecker {

using HighlightProcessId = uint64;

[[nodiscard]] HighlightProcessId TryHighlightSyntax(TextWithEntities &text);
[[nodiscard]] rpl::producer<HighlightProcessId> HighlightReady();

}
