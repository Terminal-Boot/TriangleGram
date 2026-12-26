#pragma once

#include "data/data_types.h"

namespace Ui::Text {
class CustomEmoji;
}

namespace Test {

void RegisterStubEmojiDocument(DocumentId documentId);

[[nodiscard]] std::unique_ptr<Ui::Text::CustomEmoji> MakeStubEmoji(
	DocumentId documentId);

[[nodiscard]] int StubEmojiHandedOutCount();

}
