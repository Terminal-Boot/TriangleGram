#pragma once

#include "trianglegram/data/entities.h"
#include "trianglegram/trianglegram_settings.h"
#include "history/history.h"
#include "history/history_item.h"

#include <cstring>

namespace TriangleGramMessages {

struct SavedDeletedMedia final : RuntimeComponent<SavedDeletedMedia, HistoryItem> {
	std::vector<char> serialized;
};

inline std::vector<char> serializeDeletedMedia(const MTPMessageMedia &media) {
	if (!TriangleGramSettings::getInstance().saveDeletedMessages()
		|| media.type() == mtpc_messageMediaEmpty) {
		return {};
	}
	mtpBuffer buffer;
	media.write(buffer);
	const auto begin = reinterpret_cast<const char*>(buffer.data());
	return std::vector<char>(begin, begin + buffer.size() * sizeof(mtpPrime));
}

inline MTPMessageMedia storedDeletedMedia(const TriangleGramMessageBase &message) {
	const auto &serialized = message.documentSerialized;
	if (message.documentType != -1 || serialized.empty()
		|| serialized.size() % sizeof(mtpPrime)) {
		return MTP_messageMediaEmpty();
	}
	auto buffer = mtpBuffer(serialized.size() / sizeof(mtpPrime));
	std::memcpy(buffer.data(), serialized.data(), serialized.size());
	auto begin = static_cast<const mtpPrime*>(buffer.data());
	const auto end = begin + buffer.size();
	auto result = MTPMessageMedia();
	try {
		if (result.read(begin, end) && begin == end) {
			return result;
		}
	} catch (const std::exception &) {
	}
	return MTP_messageMediaEmpty();
}

}

