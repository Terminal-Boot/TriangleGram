#pragma once

#include "ui/text/text.h"
#include "ui/text/text_block.h"

namespace Ui::Text {

struct QuoteDetails;

class BlockParser {
public:
	BlockParser(
		not_null<String*> string,
		const TextWithEntities &textWithEntities,
		const TextParseOptions &options,
		const MarkedContext &context);

private:
	struct ReadyToken {
	};

	class StartedEntity {
	public:
		struct ColorIndices {
			uint16 colorIndex = 0;
			uint16 bgIndex = 0;
		};

		enum class Type {
			Flags,
			Link,
			IndexedLink,
			CustomEmoji,
			Colorized,
		};

		explicit StartedEntity(TextBlockFlags flags);
		explicit StartedEntity(uint16 index, Type type);
		explicit StartedEntity(ColorIndices indices);

		[[nodiscard]] Type type() const;
		[[nodiscard]] std::optional<TextBlockFlags> flags() const;
		[[nodiscard]] std::optional<uint16> linkIndex() const;
		[[nodiscard]] std::optional<ColorIndices> colorIndices() const;

	private:
		static constexpr auto kBgIndexShift = 6;
		static constexpr auto kColorIndexMask = AbstractBlock::kMaxColorIndex;

		[[nodiscard]] static constexpr int PackColorIndices(
			ColorIndices indices) {
			return indices.colorIndex | (indices.bgIndex << kBgIndexShift);
		}

		const int _value = 0;
		const Type _type;

	};

	BlockParser(
		not_null<String*> string,
		TextWithEntities &&source,
		const TextParseOptions &options,
		const MarkedContext &context,
		ReadyToken);

	void trimSourceRange(const TextParseOptions &options);
	void createBlock(int skipBack = 0);
	void createNewlineBlock(bool fromOriginalText);
	void ensureAtNewline(QuoteDetails quote);

	bool checkEntities();
	void parseCurrentChar();
	void parseEmojiFromCurrent();
	void finalize(const TextParseOptions &options);

	void closeQuote();
	void finishEntities();
	void skipPassedEntities();
	void skipBadEntities();
	void skipWaitingEntity();

	bool isInvalidEntity(const EntityInText &entity) const;
	bool isLinkEntity(const EntityInText &entity) const;
	bool isReplacedEntity(const EntityInText &entity) const;

	void collectReplacedRanges();
	[[nodiscard]] bool hasReplacedPart(const EntityInText &entity) const;

	bool processCustomIndex(uint16 index);
	[[nodiscard]] uint16 pushInternal(EntityLinkData &&data);

	void parse(const TextParseOptions &options);
	void computeLinkText(
		const QString &linkData,
		QString *outLinkText,
		EntityLinkShown *outShown);

	const not_null<String*> _t;
	QString &_tText;
	std::vector<Block> &_tBlocks;
	const TextWithEntities _source;
	const MarkedContext &_context;
	const QChar * const _start = nullptr;
	const QChar *_end = nullptr;
	const QChar *_ptr = nullptr;
	const EntitiesInText::const_iterator _entitiesEnd;
	EntitiesInText::const_iterator _waitingEntity;
	QString _customEmojiData;
	const bool _multiline = false;

	std::vector<uint16> _skippedLinkIndices;
	std::vector<uint16> _linksIndexes;
	base::flat_map<uint16, uint16> _customLinkIndices;
	std::vector<int> _internalBlocks;
	ReplacedTextRanges _replacedRanges;

	std::vector<EntityLinkData> _links;
	std::vector<EntityLinkData> _internals;
	base::flat_map<
		const QChar*,
		std::vector<StartedEntity>> _startedEntities;

	uint16 _maxLinkIndex = 0;
	uint16 _maxShiftedLinkIndex = 0;

	TextBlockFlags _flags;
	uint16 _linkIndex = 0;
	uint16 _colorIndex = 0;
	uint16 _bgIndex = 0;
	uint16 _internalIndex = 0;
	uint16 _quoteIndex = 0;
	int _quoteStartPosition = 0;
	EmojiPtr _emoji = nullptr;
	int _blockStart = 0;
	int _diacritics = 0;
	bool _newlineAwaited = false;

	QChar _ch;
	int _emojiLookback = 0;
	bool _allowDiacritic = false;

};

}
