#pragma once

#include "ui/text/text.h"
#include "ui/text/text_block.h"
#include "ui/text/text_shaper.h"
#include "ui/text/text_word.h"

namespace Ui::Text {

class WordParser {
public:
	explicit WordParser(not_null<String*> string);

private:
	struct ScriptLine {
		int length = 0;
		Fixed textWidth;
	};
	struct LineBreakHelper {
		ScriptLine tmpData;
		ScriptLine spaceData;

		ShapedItem shaped;
		ShapedItem previousShaped;
		int itemPosition = 0;
		int previousOffset = 0;

		int currentPosition = 0;

		Fixed rightBearing;

		bool whiteSpaceOrObject = true;

		void saveCurrentGlyph();
		void calculateRightBearing();
		void calculateRightBearingForPreviousGlyph();

		[[nodiscard]] Fixed negativeRightBearing() const;

	};
	[[nodiscard]] static Paragraph &ResolveParagraph(
		not_null<const String*> t,
		Paragraph &paragraph);

	void parse();

	void moveToNewItem();

	void pushAccumulatedWord();
	void processSingleGlyphItem(Fixed added = 0);
	void wordProcessed(int nextWordStart, bool spaces = false);
	void wordContinued(int nextPartStart, bool spaces = false);
	void accumulateWhitespaces();
	void ensureWordForRightPadding();
	void maybeStartUnfinishedWord();
	void pushFinishedWord(uint16 position, Fixed width, Fixed rbearing);
	void pushUnfinishedWord(uint16 position, Fixed width, Fixed rbearing);
	void pushNewline(uint16 position, int newlineBlockIndex);

	void addNextCluster(int &pos, int end, ScriptLine &line);

	[[nodiscard]] bool isLineBreak(int index) const;
	[[nodiscard]] bool isSpaceBreak(int index) const;
	[[nodiscard]] bool clusterIsWhitespace(int index) const;

	const not_null<String*> _t;
	QString &_tText;
	std::vector<Block> &_tBlocks;
	std::vector<Word> &_tWords;
	Paragraph _paragraph;
	LineShaper _shaper;
	LineBreakHelper _lbh;
	int _wordStart = 0;
	bool _addingEachGrapheme = false;
	int _lastGraphemeBoundaryPosition = -1;
	ScriptLine _lastGraphemeBoundaryLine;
	Item _current;
	int _item = -1;
	int _newItem = -1;
	int _itemEnd = 0;

};

}
