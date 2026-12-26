#pragma once

#include "core/mime_type.h"

class DocumentData;
class HistoryItem;

namespace Test {

struct OpenHandoff {
	QString branch;
	QString path;
	QString extension;
	QString imageMime;
	QString imageSource;
	Core::NameType nameType = Core::NameType::Unknown;
	bool isNull = false;
	bool isTheme = false;
	bool loadedFull = false;
	bool canBePlayed = false;
	bool isAudioFile = false;
	bool isVoiceMessage = false;
	bool isVideoMessage = false;
	bool isSong = false;
	bool isVideoFile = false;
	bool isImageInApp = false;
	bool sizeOverImageLimit = false;
	bool imageReadable = false;
	bool pathExists = false;
	bool markdownCandidate = false;
	bool ipRevealing = false;
	bool byContent = false;
	bool ipRevealWarning = false;
	bool noWarningExtension = false;
	bool peerVerified = false;
	bool launcherWouldWarn = false;
	bool forcesOpenWith = false;
};

struct OpenHandoffExpected {
	std::optional<QString> branch;
	std::optional<QString> path;
	std::optional<Core::NameType> nameType;
	std::optional<bool> pathExists;
	std::optional<bool> canBePlayed;
	std::optional<bool> markdownCandidate;
	std::optional<bool> launcherWouldWarn;
};

[[nodiscard]] OpenHandoff DescribeOpenHandoff(
	not_null<DocumentData*> document,
	HistoryItem *item);

void LogOpenHandoff(const QString &surface, const OpenHandoff &handoff);

OpenHandoff CheckOpenHandoff(
	const QString &surface,
	not_null<DocumentData*> document,
	HistoryItem *item,
	const OpenHandoffExpected &expected = {});

}
