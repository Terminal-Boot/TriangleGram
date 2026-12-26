// Copyright @Radolyn, 2026
#include "trianglegram/features/translator/html_parser.h"

namespace TriangleGram::Translator::Html {


QString entitiesToHtml(const TextWithEntities &text) {
	return text.text;
}

TextWithEntities htmlToEntities(const QString &text) {
	TextWithEntities result = {.text = text};

	TextUtilities::ApplyServerCleaning(result);
	TextUtilities::ParseEntities(result, TextParseLinks | TextParseMentions | TextParseHashtags | TextParseBotCommands);
	TextUtilities::Trim(result);

	return result;
}

}