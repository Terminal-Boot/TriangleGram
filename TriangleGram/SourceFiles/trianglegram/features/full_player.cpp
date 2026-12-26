#include "trianglegram/features/full_player.h"

#include "base/call_delayed.h"
#include "base/timer.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/file_utilities.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "media/audio/media_audio.h"
#include "media/media_common.h"
#include "media/player/media_player_instance.h"
#include "trianglegram/trianglegram_ui_settings.h"
#include "ui/effects/animations.h"
#include "ui/image/image.h"
#include "ui/layers/box_content.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_session_controller.h"
#include "styles/palette.h"
#include "styles/style_layers.h"
#include "styles/style_media_player.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_trianglegram_styles.h"
#include "styles/style_widgets.h"

#include <QtCore/QBuffer>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QSaveFile>
#include <QtCore/QSet>
#include <QtCore/QUrlQuery>
#include <QtGui/QClipboard>
#include <QtGui/QConicalGradient>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QDesktopServices>
#include <QtGui/QGuiApplication>
#include <QtGui/QLinearGradient>
#include <QtGui/QPaintEvent>
#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <crl/crl_object_on_queue.h>
#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace TriangleGram::FullPlayer {
namespace {

using Type = AudioMsgId::Type;

constexpr auto kCoverSize = QSize(768, 768);
constexpr auto kCoverFileLimit = 4 * 1024 * 1024;
constexpr auto kLyricsFileLimit = 256 * 1024;
constexpr auto kPlayerCacheLimit = 96 * 1024 * 1024;

[[nodiscard]] QString PlayerCacheDirectory() {
	return cWorkingDir() + u"tdata/trianglegram/player/cache/"_q;
}

[[nodiscard]] QString CoverPath(const QString &key, bool custom) {
	return (custom
		? cWorkingDir() + u"tdata/trianglegram/player/covers/"_q
		: PlayerCacheDirectory()) + key + u".png"_q;
}

[[nodiscard]] QByteArray ReadPlayerFile(const QString &path, int limit) {
	auto file = QFile(path);
	if (!file.open(QIODevice::ReadOnly) || file.size() > limit) {
		return {};
	}
	const auto data = file.read(limit + 1);
	return (data.size() <= limit) ? data : QByteArray();
}

[[nodiscard]] bool SavePlayerFile(
		const QString &path,
		const QByteArray &data,
		int limit) {
	if (data.isEmpty()
		|| data.size() > limit
		|| !QDir().mkpath(QFileInfo(path).absolutePath())) {
		return false;
	}
	auto file = QSaveFile(path);
	return file.open(QIODevice::WriteOnly)
		&& (file.write(data) == data.size())
		&& file.commit();
}

void TrimPlayerCache(const QDir &directory) {
	const auto entries = directory.entryInfoList(
		{ u"*.png"_q, u"*.json"_q },
		QDir::Files | QDir::NoSymLinks,
		QDir::Time);
	auto size = qint64(0);
	for (const auto &entry : entries) {
		size += entry.size();
		if (size > kPlayerCacheLimit) {
			QFile::remove(entry.absoluteFilePath());
		}
	}
}

[[nodiscard]] QImage ReadPlayerCover(const QString &path) {
	return Images::Read({
		.content = ReadPlayerFile(path, kCoverFileLimit),
		.maxSize = kCoverSize,
	}).image;
}

[[nodiscard]] bool SavePlayerCover(const QString &path, const QImage &image) {
	auto data = QByteArray();
	auto buffer = QBuffer(&data);
	return buffer.open(QIODevice::WriteOnly)
		&& image.save(&buffer, "PNG")
		&& SavePlayerFile(path, data, kCoverFileLimit);
}

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

struct Line {
	crl::time time = 0;
	QString text;
	int top = 0;
	int height = 0;
};

[[nodiscard]] int FirstLineAt(const std::vector<Line> &lines, int y) {
	const auto it = std::upper_bound(
		lines.begin(), lines.end(), y, [](int y, const Line &line) {
			return y < line.top + line.height;
		});
	return int(it - lines.begin());
}

enum class Lyrics {
	Loading,
	Synced,
	Plain,
	None,
};

enum class Button {
	None,
	Previous,
	Play,
	Next,
	Slider,
	Volume,
	Mute,
	Line,
	Shuffle,
	Repeat,
	ShowMessage,
	CopyLyrics,
	Title,
	Artist,
};

[[nodiscard]] QUrl MusicSearchUrl(const QString &artist, const QString &title) {
	const auto query = (artist + QLatin1Char(' ') + title).simplified();
	return query.isEmpty()
		? QUrl()
		: QUrl::fromEncoded("https://www.google.com/search?q=" + QUrl::toPercentEncoding(query));
}

[[nodiscard]] QNetworkRequest MakeLyricsRequest(
		const QUrl &url,
		const QString &userAgent,
		int timeoutMs = 5000) {
	auto request = QNetworkRequest(url);
	request.setHeader(QNetworkRequest::UserAgentHeader, userAgent);
	request.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	request.setTransferTimeout(timeoutMs);
	return request;
}

[[nodiscard]] bool IsTimeoutError(QNetworkReply::NetworkError error) {
	return error == QNetworkReply::OperationCanceledError
		|| error == QNetworkReply::TimeoutError;
}

struct NetEaseCandidate {
	qint64 id = 0;
	QString artist;
	QString title;
	QString coverUrl;
};

struct GeniusCandidate {
	QString url;
	QString artist;
	QString title;
	QString coverUrl;
};

[[nodiscard]] bool IsLyricMetaLine(const QString &line) {
	static const auto meta = QRegularExpression(
		u"^(?:作词|作曲|编曲|制作人|混音|母带|和声|吉他|贝斯|鼓|录音|by:|ti:|ar:|al:|offset:)"_q,
		QRegularExpression::CaseInsensitiveOption);
	return line.isEmpty() || meta.match(line).hasMatch();
}

[[nodiscard]] std::vector<Line> ParseSynced(const QString &text) {
	static const auto tagRe = QRegularExpression(
		u"\\[(\\d+):(\\d+(?:\\.\\d+)?)\\]"_q);
	auto result = std::vector<Line>();
	for (const auto &rawLine : text.split('\n')) {
		const auto trimmed = rawLine.trimmed();
		auto it = tagRe.globalMatch(trimmed);
		auto times = std::vector<crl::time>();
		auto lastEnd = 0;
		while (it.hasNext()) {
			const auto match = it.next();
			if (match.capturedStart() != lastEnd) {
				break;
			}
			times.push_back(
				match.captured(1).toInt() * crl::time(60000)
				+ crl::time(match.captured(2).toDouble() * 1000));
			lastEnd = match.capturedEnd();
		}
		if (times.empty()) {
			continue;
		}
		const auto content = trimmed.mid(lastEnd).trimmed();
		if (content.contains(QString::fromUtf8("纯音乐"))) {
			continue;
		}
		if (!content.isEmpty() && IsLyricMetaLine(content)) {
			continue;
		}
		for (const auto t : times) {
			result.push_back({ .time = t, .text = content });
		}
	}
	std::stable_sort(result.begin(), result.end(), [](const Line &a, const Line &b) {
		return a.time < b.time;
	});
	return result;
}

[[nodiscard]] bool HasCyrillic(const QString &text) {
	for (const auto ch : text) {
		if (ch.unicode() >= 0x0400 && ch.unicode() <= 0x04FF) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] bool HasLatin(const QString &text) {
	for (const auto ch : text) {
		const auto u = ch.unicode();
		if ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z')) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] QString TranslitRu(const QString &text) {
	auto out = QString();
	out.reserve(text.size() * 2);
	for (const auto ch : text.toLower()) {
		switch (ch.unicode()) {
		case 0x0430: case 0x04D9: out += 'a'; break;
		case 0x0431: out += 'b'; break;
		case 0x0432: out += 'v'; break;
		case 0x0433: case 0x0493: out += 'g'; break;
		case 0x0434: out += 'd'; break;
		case 0x0435: case 0x0451: case 0x044D: out += 'e'; break;
		case 0x0436: out += u"zh"_q; break;
		case 0x0437: out += 'z'; break;
		case 0x0438: case 0x0456: out += 'i'; break;
		case 0x0439: case 0x044B: out += 'y'; break;
		case 0x043A: case 0x049B: out += 'k'; break;
		case 0x043B: out += 'l'; break;
		case 0x043C: out += 'm'; break;
		case 0x043D: case 0x04A3: out += 'n'; break;
		case 0x043E: case 0x04E9: out += 'o'; break;
		case 0x043F: out += 'p'; break;
		case 0x0440: out += 'r'; break;
		case 0x0441: out += 's'; break;
		case 0x0442: out += 't'; break;
		case 0x0443: case 0x04B1: case 0x04AF: out += 'u'; break;
		case 0x0444: out += 'f'; break;
		case 0x0445: out += u"kh"_q; break;
		case 0x04BA: out += 'h'; break;
		case 0x0446: out += u"ts"_q; break;
		case 0x0447: out += u"ch"_q; break;
		case 0x0448: out += u"sh"_q; break;
		case 0x0449: out += u"shch"_q; break;
		case 0x044A: case 0x044C: break;
		case 0x044E: out += u"yu"_q; break;
		case 0x044F: out += u"ya"_q; break;
		default: out += ch; break;
		}
	}
	return out;
}

[[nodiscard]] QStringList NormTokens(const QString &text) {
	static const auto apos = QRegularExpression(u"['’`]"_q);
	static const auto tokenRe = QRegularExpression(u"[a-z0-9\\x{0400}-\\x{04ff}]+"_q);
	auto s = text.toLower();
	s.replace(QChar(0x0451), QChar(0x0435));
	s.replace(apos, QString());
	auto result = QStringList();
	auto it = tokenRe.globalMatch(s);
	while (it.hasNext()) {
		result.push_back(it.next().captured(0));
	}
	return result;
}

[[nodiscard]] QString NormCompact(const QString &text) {
	return NormTokens(text).join(QString());
}

[[nodiscard]] QString CoverArtistKey(const QString &artist) {
	const auto key = NormCompact(artist);
	return (key == u"плм"_q) ? u"полматери"_q : key;
}

[[nodiscard]] QString ExtractYouTubeId(const QString &stem) {
	static const auto plusId = QRegularExpression(
		u"^[A-Za-z0-9_-]{12,32}\\+([A-Za-z0-9_-]{11})$"_q);
	if (const auto m = plusId.match(stem); m.hasMatch()) {
		return m.captured(1);
	}
	static const auto bracketId = QRegularExpression(
		u"\\[([A-Za-z0-9_-]{11})\\]$"_q);
	if (const auto m = bracketId.match(stem); m.hasMatch()) {
		return m.captured(1);
	}
	return QString();
}

[[nodiscard]] bool LooksOpaqueId(const QString &text) {
	const auto s = text.trimmed();
	if (s.isEmpty() || s.contains(' ') || HasCyrillic(s)) {
		return false;
	}
	static const auto plusHash = QRegularExpression(
		u"^[A-Za-z0-9_-]{12,32}\\+[A-Za-z0-9_-]{8,16}$"_q);
	if (plusHash.match(s).hasMatch()) {
		return true;
	}
	if (s.size() >= 20) {
		auto hasUpper = false;
		auto hasLower = false;
		auto hasDigit = false;
		for (const auto ch : s) {
			if (ch.isUpper()) hasUpper = true;
			else if (ch.isLower()) hasLower = true;
			else if (ch.isDigit()) hasDigit = true;
		}
		if (hasUpper && hasLower && hasDigit) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] QString CleanCore(QString text) {
	static const auto brackets = QRegularExpression(
		u"[\\(\\[\\{][^\\)\\]\\}]*[\\)\\]\\}]"_q);
	static const auto trailingDots = QRegularExpression(u"[\\.\\x{2026}]+$"_q);
	static const auto noiseList = std::vector<QRegularExpression>{
		QRegularExpression(
			u"\\b(?:official\\s+)?(?:animated\\s+)?(?:music\\s+|lyric\\s+)?video\\b.*$"_q,
			QRegularExpression::CaseInsensitiveOption),
		QRegularExpression(
			QString::fromUtf8("\\b(?:official\\s+)?(?:audio|visualizer|lyrics?|clip|клип|премьера\\s+трека)\\b.*$"),
			QRegularExpression::CaseInsensitiveOption),
		QRegularExpression(
			u"\\b(?:fnaf|five\\s+nights\\s+at\\s+freddy'?s|sister\\s+location|undertale|hazbin\\s+hotel|bendy\\s+and\\s+the\\s+ink\\s+machine|the\\s+amazing\\s+digital\\s+circus)\\b(?:\\s+(?:song|rap|animation|animated|music|video|ost))?"_q,
			QRegularExpression::CaseInsensitiveOption),
		QRegularExpression(
			u"\\b(?:minecraft|sfm)\\b(?:\\s+(?:song|animation|rap))?"_q,
			QRegularExpression::CaseInsensitiveOption),
		QRegularExpression(
			QString::fromUtf8("\\b(?:кавер|cover|на\\s+русском|русский\\s+кавер|перевод|озвучка|rus\\s+cover|russian\\s+cover)\\b"),
			QRegularExpression::CaseInsensitiveOption),
		QRegularExpression(
			u"\\b(?:feat\\.?|ft\\.?|featuring)\\s+.*$"_q,
			QRegularExpression::CaseInsensitiveOption),
		QRegularExpression(
			u"\\b(?:full\\s+version|remastered|remaster|hd|4k)\\b"_q,
			QRegularExpression::CaseInsensitiveOption),
	};
	static const auto trailSep = QRegularExpression(u"\\s+[\\-\\|:/]+\\s*$"_q);
	static const auto leadJunk = QRegularExpression(QString::fromUtf8("^[\\-\\|:/\\s\"'«»]+"));
	static const auto trailJunk = QRegularExpression(QString::fromUtf8("[\\-\\|:/\\s\"'«»]+$"));
	text = text.trimmed();
	text.replace(brackets, u" "_q);
	text.replace(trailingDots, QString());
	for (const auto &re : noiseList) {
		text.replace(re, u" "_q);
	}
	text.replace(trailSep, QString());
	text.replace(leadJunk, QString());
	text.replace(trailJunk, QString());
	return text.simplified();
}

[[nodiscard]] bool IsRussianCover(const QString &fullText) {
	static const auto ruCoverRe = QRegularExpression(
		QString::fromUtf8("(?:на\\s+русском|rus\\s*cover|russian\\s*cover|перевод\\s+на\\s+рус|кавер.*на\\s+рус|на\\s+рус.*кавер|озвучка.*кавер|кавер.*озвучка)"),
		QRegularExpression::CaseInsensitiveOption);
	if (ruCoverRe.match(fullText).hasMatch()) {
		return true;
	}
	if (fullText.contains(QString::fromUtf8("кавер"), Qt::CaseInsensitive)
		&& HasLatin(fullText)) {
		return true;
	}
	return false;
}

[[nodiscard]] QString DecodeHtmlEntities(QString text) {
	text.replace(u"&amp;"_q, u"&"_q);
	text.replace(u"&quot;"_q, u"\""_q);
	text.replace(u"&apos;"_q, u"'"_q);
	text.replace(u"&lt;"_q, u"<"_q);
	text.replace(u"&gt;"_q, u">"_q);
	text.replace(u"&nbsp;"_q, u" "_q);
	static const auto hexEnt = QRegularExpression(u"&#x([0-9a-fA-F]+);"_q);
	auto hexMatch = hexEnt.globalMatch(text);
	auto hexReps = std::vector<std::pair<QString, QString>>();
	while (hexMatch.hasNext()) {
		const auto m = hexMatch.next();
		auto ok = false;
		const auto code = m.captured(1).toUInt(&ok, 16);
		if (ok && code > 0 && code <= 0xFFFF) {
			hexReps.emplace_back(m.captured(0), QString(QChar(code)));
		}
	}
	for (const auto &[from, to] : hexReps) {
		text.replace(from, to);
	}
	static const auto decEnt = QRegularExpression(u"&#(\\d+);"_q);
	auto decMatch = decEnt.globalMatch(text);
	auto decReps = std::vector<std::pair<QString, QString>>();
	while (decMatch.hasNext()) {
		const auto m = decMatch.next();
		auto ok = false;
		const auto code = m.captured(1).toUInt(&ok, 10);
		if (ok && code > 0 && code <= 0xFFFF) {
			decReps.emplace_back(m.captured(0), QString(QChar(code)));
		}
	}
	for (const auto &[from, to] : decReps) {
		text.replace(from, to);
	}
	return text;
}

[[nodiscard]] QString ExtractGeniusLyrics(const QString &page) {
	static const auto openContainer = QRegularExpression(
		u"<div\\b[^>]*data-lyrics-container=\"true\"[^>]*>"_q);
	static const auto divTag = QRegularExpression(u"<(/?)div\\b[^>]*>"_q);
	static const auto excludeDiv = QRegularExpression(
		u"<div\\b[^>]*data-exclude-from-selection=\"true\"[^>]*>"_q);
	static const auto brTag = QRegularExpression(
		u"<br\\s*/?>"_q,
		QRegularExpression::CaseInsensitiveOption);
	static const auto anyTag = QRegularExpression(u"<[^>]+>"_q);
	auto chunks = QStringList();
	auto pos = 0;
	while (true) {
		const auto om = openContainer.match(page, pos);
		if (!om.hasMatch()) {
			break;
		}
		const auto start = om.capturedEnd();
		auto depth = 1;
		auto endPos = -1;
		auto nextPos = start;
		auto it = divTag.globalMatch(page, start);
		while (it.hasNext()) {
			const auto tm = it.next();
			if (tm.captured(1) == u"/"_q) {
				--depth;
			} else {
				++depth;
			}
			if (depth == 0) {
				endPos = tm.capturedStart();
				nextPos = tm.capturedEnd();
				break;
			}
		}
		if (endPos < 0) {
			break;
		}
		auto chunk = page.mid(start, endPos - start);
		while (true) {
			const auto ex = excludeDiv.match(chunk);
			if (!ex.hasMatch()) {
				break;
			}
			auto exDepth = 1;
			auto exEnd = -1;
			auto exIt = divTag.globalMatch(chunk, ex.capturedEnd());
			while (exIt.hasNext()) {
				const auto et = exIt.next();
				exDepth += (et.captured(1) == u"/"_q) ? -1 : 1;
				if (exDepth == 0) {
					exEnd = et.capturedEnd();
					break;
				}
			}
			if (exEnd < 0) {
				break;
			}
			chunk.remove(ex.capturedStart(), exEnd - ex.capturedStart());
		}
		chunk.replace(brTag, u"\n"_q);
		chunk.replace(anyTag, QString());
		chunk = DecodeHtmlEntities(chunk).trimmed();
		if (!chunk.isEmpty()) {
			chunks.push_back(chunk);
		}
		pos = nextPos;
	}
	return chunks.join(u"\n\n"_q);
}

struct ParsedQuery {
	QString artist;
	QString firstArtist;
	QString coverArtist;
	QString title;
	QString titleParen;
	bool requireCyrillic = false;
	bool strictArtist = false;
};

[[nodiscard]] QString FirstArtist(const QString &artist) {
	static const auto split = QRegularExpression(
		u"\\s*(,|&|\\bx\\b|\\band\\b|;)\\s*"_q,
		QRegularExpression::CaseInsensitiveOption);
	const auto parts = artist.split(split, Qt::SkipEmptyParts);
	return parts.isEmpty() ? artist : parts.front().trimmed();
}

[[nodiscard]] ParsedQuery ParseTrackQuery(
		const QString &rawTitle,
		const QString &rawPerformer,
		const QString &rawFilename,
		const QString &ytAuthor) {
	const auto full = rawPerformer + ' ' + rawTitle + ' ' + rawFilename + ' ' + ytAuthor;
	const auto ruCover = IsRussianCover(full);
	const auto fromTags = !rawPerformer.trimmed().isEmpty() && !rawTitle.trimmed().isEmpty();

	auto t = rawTitle.trimmed();
	auto a = rawPerformer.trimmed();
	static const auto topicSuffix = QRegularExpression(
		u"\\s*-\\s*Topic$"_q,
		QRegularExpression::CaseInsensitiveOption);
	a.replace(topicSuffix, QString());
	a = a.trimmed();

	auto quoted = QString();
	static const auto quoteRe = QRegularExpression(u"\"([^\"]{2,60})\""_q);
	if (const auto qm = quoteRe.match(t); qm.hasMatch()) {
		quoted = qm.captured(1).trimmed();
	}

	auto parenArtist = QString();
	static const auto parenArtRe = QRegularExpression(u"\\(([A-Za-z0-9\\s&\\.'-]{2,30})\\)\\s*$"_q);
	static const auto parenBadRe = QRegularExpression(
		u"official|video|audio|cover|rus|song|version|remaster|live|feat|ft"_q,
		QRegularExpression::CaseInsensitiveOption);
	if (const auto pm = parenArtRe.match(t); pm.hasMatch()
		&& !parenBadRe.match(pm.captured(1)).hasMatch()) {
		parenArtist = pm.captured(1).trimmed();
	}

	auto work = t;
	auto segs = QStringList();
	static const auto trailId = QRegularExpression(u"_\\d{6,}$"_q);
	if (!fromTags) {
		work.replace(trailId, QString());
	}
	if (!fromTags && !work.contains(' ') && work.count('-') >= 2 && !work.contains('_')) {
		work.replace('-', ' ');
		segs.push_back(work);
	} else {
		static const auto segSplit = QRegularExpression(u"\\s*[\\|｜]\\s*|_{2,}|\\s+_\\s+|\\s+//\\s+"_q);
		for (auto seg : work.split(segSplit, Qt::SkipEmptyParts)) {
			if (!fromTags) {
				seg.replace('_', ' ');
			}
			seg = seg.simplified();
			if (!seg.isEmpty()) {
				segs.push_back(seg);
			}
		}
		work = segs.join(u" | "_q);
	}

	const auto looksLikeYtTitle = t.contains('|')
		|| t.contains(QChar(0xFF5C))
		|| t.contains(u"Animation"_q, Qt::CaseInsensitive)
		|| t.contains(u"Music Video"_q, Qt::CaseInsensitive)
		|| t.contains(u"Official Video"_q, Qt::CaseInsensitive)
		|| t.contains(u"SFM"_q, Qt::CaseInsensitive);

	{
		static const auto byRe = QRegularExpression(
			u"\\bby\\s+([A-Za-z0-9\\x{0400}-\\x{04ff}][A-Za-z0-9\\x{0400}-\\x{04ff}\\s&\\.'-]{1,35})"_q,
			QRegularExpression::CaseInsensitiveOption);
		static const auto byStopRe = QRegularExpression(
			QString::fromUtf8("\\b(?:bendy|fnaf|undertale|hazbin|song|rap|sfm|animation|official|кавер|на\\s+русском|lenich)\\b|\\||\\(|\\["),
			QRegularExpression::CaseInsensitiveOption);
		if (const auto bm = byRe.match(work); bm.hasMatch()) {
			auto cand = bm.captured(1);
			if (const auto sm = byStopRe.match(cand); sm.hasMatch()) {
				cand = cand.left(sm.capturedStart());
			}
			cand = cand.trimmed();
			while (!cand.isEmpty() && (cand.endsWith('-') || cand.endsWith('_'))) {
				cand.chop(1);
				cand = cand.trimmed();
			}
			if (!cand.isEmpty()) {
				if (a.isEmpty() || looksLikeYtTitle) {
					a = cand;
				}
				work = (work.left(bm.capturedStart()) + ' ' + work.mid(bm.capturedEnd())).simplified();
				segs = work.split(u" | "_q, Qt::SkipEmptyParts);
			}
		}
	}

	if (a.isEmpty() || looksLikeYtTitle || work.contains(u" - "_q) || work.contains(QString::fromUtf8(" – ")) || work.contains(QString::fromUtf8(" — ")) || work.contains(u": "_q)) {
		const auto seps = std::vector<QString>{
			u" - "_q,
			QString::fromUtf8(" – "),
			QString::fromUtf8(" — "),
			u": "_q,
		};
		const auto refChannel = !ytAuthor.isEmpty() ? ytAuthor : a;
		const auto aNorm = NormCompact(a);
		for (const auto &sep : seps) {
			const auto idx = work.indexOf(sep);
			if (idx > 0) {
				const auto left = work.left(idx).trimmed();
				const auto right = work.mid(idx + sep.size()).trimmed();
				if (!left.isEmpty() && !right.isEmpty()) {
					const auto leftNorm = NormCompact(left);
					const auto rightCleanNorm = NormCompact(CleanCore(right));
					const auto refNorm = NormCompact(refChannel);
					if (!aNorm.isEmpty() && !leftNorm.isEmpty()
						&& (leftNorm.contains(aNorm) || aNorm.contains(leftNorm))) {
						work = right;
					} else if (!refNorm.isEmpty() && !rightCleanNorm.isEmpty()
						&& (rightCleanNorm.startsWith(refNorm) || refNorm.startsWith(rightCleanNorm))) {
						a = right;
						work = left;
					} else if (a.isEmpty() || looksLikeYtTitle) {
						a = left;
						work = right;
					} else {
						break;
					}
					segs = work.split(u" | "_q, Qt::SkipEmptyParts);
					break;
				}
			}
		}
	}

	if (segs.size() > 1) {
		static const auto skipSegRe = QRegularExpression(
			QString::fromUtf8("^(?:ost\\b|сериал)"),
			QRegularExpression::CaseInsensitiveOption);
		auto goodSegs = QStringList();
		for (const auto &s : segs) {
			const auto c = CleanCore(s);
			if (!c.isEmpty() && !skipSegRe.match(c).hasMatch()) {
				goodSegs.push_back(c);
			}
		}
		if (!goodSegs.isEmpty()) {
			work = goodSegs.front();
			if (!quoted.isEmpty() && !work.contains(quoted, Qt::CaseInsensitive)) {
				quoted.clear();
			}
		}
	}

	if (a.isEmpty() && HasLatin(work) && HasCyrillic(work)) {
		const auto wClean = CleanCore(work);
		static const auto mixRe = QRegularExpression(
			u"^([A-Za-z0-9\\s\\-'&\\.]{3,}?)\\s+([\\x{0400}-\\x{04ff}].+)$"_q);
		if (const auto m = mixRe.match(wClean); m.hasMatch()) {
			const auto latPart = m.captured(1).trimmed();
			const auto cyrPart = m.captured(2).trimmed();
			if (latPart.split(' ', Qt::SkipEmptyParts).size() <= 4
				&& cyrPart.split(' ', Qt::SkipEmptyParts).size() >= 2) {
				a = latPart;
				work = cyrPart;
			}
		}
	}

	if ((a.isEmpty() || looksLikeYtTitle) && !parenArtist.isEmpty()) {
		a = parenArtist;
	}
	const auto hasDerivedArtist = !a.isEmpty();
	if (a.isEmpty() && !ytAuthor.isEmpty()) {
		a = ytAuthor;
	}

	auto titleMain = CleanCore(!quoted.isEmpty() ? quoted : work);
	static const auto leadSongRe = QRegularExpression(
		QString::fromUtf8("^песня\\s+"),
		QRegularExpression::CaseInsensitiveOption);
	if (leadSongRe.match(titleMain).hasMatch()) {
		const auto withoutSong = QString(titleMain).replace(leadSongRe, QString()).trimmed();
		if (withoutSong.split(' ', Qt::SkipEmptyParts).size() >= 2) {
			titleMain = withoutSong;
		}
	}
	static const auto strayTailLetter = QRegularExpression(u"\\s+[a-zA-Z]$"_q);
	titleMain.replace(strayTailLetter, QString());
	titleMain = titleMain.simplified();

	static const auto squareBrackets = QRegularExpression(u"\\[[^\\]]*\\]"_q);
	static const auto trailDots = QRegularExpression(u"[\\.\\x{2026}]+$"_q);
	auto titleWithParen = work;
	titleWithParen.replace(trailDots, QString());
	titleWithParen.replace(squareBrackets, QString());
	titleWithParen = titleWithParen.simplified();
	if (titleWithParen == titleMain) {
		titleWithParen.clear();
	}

	auto artistClean = CleanCore(a);
	static const auto camel1 = QRegularExpression(u"([A-Z]{2,})([A-Z][a-z])"_q);
	artistClean.replace(camel1, u"\\1 \\2"_q);
	artistClean = artistClean.simplified();

	auto coverArtist = QString();
	if (ruCover) {
		const auto candCover = !ytAuthor.isEmpty() ? CleanCore(ytAuthor) : CleanCore(rawPerformer);
		if (!candCover.isEmpty() && NormCompact(candCover) != NormCompact(artistClean)) {
			coverArtist = candCover;
		}
	}

	const auto requireCyr = ruCover || (HasCyrillic(titleMain) && !HasLatin(titleMain));
	return {
		.artist = artistClean,
		.firstArtist = FirstArtist(artistClean),
		.coverArtist = coverArtist,
		.title = titleMain,
		.titleParen = titleWithParen,
		.requireCyrillic = requireCyr,
		.strictArtist = !looksLikeYtTitle && (fromTags || hasDerivedArtist),
	};
}

[[nodiscard]] bool LyricsMatchesLanguage(const QString &text, bool requireCyrillic) {
	if (text.trimmed().isEmpty()) {
		return false;
	}
	static const auto tsRe = QRegularExpression(u"\\[\\d+:\\d+(?:\\.\\d+)?\\]"_q);
	auto body = QString();
	for (auto ln : text.split('\n')) {
		ln.replace(tsRe, QString());
		ln = ln.trimmed();
		if (ln.contains(QString::fromUtf8("纯音乐"))) {
			return false;
		}
		if (IsLyricMetaLine(ln)) {
			continue;
		}
		body += ln;
		body += '\n';
	}
	if (body.size() < 25) {
		return false;
	}
	if (requireCyrillic) {
		auto cyr = 0;
		auto lat = 0;
		for (const auto ch : body) {
			const auto u = ch.unicode();
			if (u >= 0x0400 && u <= 0x04FF) {
				++cyr;
			} else if ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z')) {
				++lat;
			}
		}
		const auto alpha = cyr + lat;
		if (alpha == 0 || (double(cyr) / alpha) < 0.35) {
			return false;
		}
	}
	return true;
}

[[nodiscard]] int ScoreCandidate(
		const ParsedQuery &q,
		const QString &candArtist,
		const QString &candTitle,
		double candDurSec,
		int targetDurSec,
		bool synced) {
	auto diff = 0.;
	if (targetDurSec > 0 && candDurSec > 0.) {
		diff = std::abs(candDurSec - targetDurSec);
		if (diff > 35.) {
			return -1;
		}
	}

	const auto qtList = NormTokens(q.title);
	if (qtList.isEmpty()) {
		return -1;
	}
	const auto qtSet = QSet<QString>(qtList.begin(), qtList.end());

	static const auto badVariants = QSet<QString>{
		u"reprise"_q, u"instrumental"_q, u"karaoke"_q,
		u"nightcore"_q, u"sped"_q, u"slowed"_q, u"8d"_q, u"big"_q,
	};
	const auto qAllList = NormTokens(q.title + ' ' + q.artist);
	const auto qAllSet = QSet<QString>(qAllList.begin(), qAllList.end());
	for (const auto &tok : NormTokens(candTitle)) {
		if (badVariants.contains(tok) && !qAllSet.contains(tok)) {
			return -1;
		}
	}

	auto candArtEff = candArtist;
	auto ctRaw = CleanCore(candTitle);
	const auto sepIdx = candTitle.indexOf(u" - "_q);
	const auto qaComp = NormCompact(q.firstArtist);
	if (sepIdx > 0 && !qaComp.isEmpty()) {
		const auto leftComp = NormCompact(candTitle.left(sepIdx));
		if (leftComp.contains(qaComp)) {
			candArtEff = candTitle.left(sepIdx);
			ctRaw = CleanCore(candTitle.mid(sepIdx + 3));
		}
	}

	auto ctList = NormTokens(ctRaw);
	if (ctList.isEmpty()) {
		ctList = NormTokens(candTitle);
	}
	if (ctList.isEmpty()) {
		return -1;
	}
	const auto ctSet = QSet<QString>(ctList.begin(), ctList.end());

	auto inter = 0;
	for (const auto &tok : qtSet) {
		if (ctSet.contains(tok)) {
			++inter;
		}
	}
	auto recall = double(inter) / qtSet.size();
	auto prec = double(inter) / ctSet.size();

	if (recall < 0.65) {
		const auto qtTrList = NormTokens(TranslitRu(q.title));
		const auto ctTrList = NormTokens(TranslitRu(ctRaw));
		if (!qtTrList.isEmpty() && !ctTrList.isEmpty()) {
			const auto qtTr = QSet<QString>(qtTrList.begin(), qtTrList.end());
			const auto ctTr = QSet<QString>(ctTrList.begin(), ctTrList.end());
			auto interTr = 0;
			for (const auto &tok : qtTr) {
				if (ctTr.contains(tok)) {
					++interTr;
				}
			}
			const auto r2 = double(interTr) / qtTr.size();
			if (r2 > recall) {
				recall = r2;
				prec = double(interTr) / ctTr.size();
			}
		}
	}

	if (recall < 0.65) {
		return -1;
	}
	if (qtSet.size() == 1 && prec < 0.5) {
		return -1;
	}

	auto artScore = 0;
	if (!q.firstArtist.isEmpty()) {
		const auto caComp = NormCompact(candArtEff);
		const auto qaTr = NormCompact(TranslitRu(q.firstArtist));
		const auto caTr = NormCompact(TranslitRu(candArtEff));
		const auto qaTokList = NormTokens(TranslitRu(q.artist));
		const auto caTokList = NormTokens(TranslitRu(candArtEff));
		const auto qaTok = QSet<QString>(qaTokList.begin(), qaTokList.end());
		const auto caTok = QSet<QString>(caTokList.begin(), caTokList.end());
		auto artInter = 0;
		for (const auto &tok : qaTok) {
			if (caTok.contains(tok)) {
				++artInter;
			}
		}
		if (!qaComp.isEmpty() && !caComp.isEmpty()
			&& (caComp.contains(qaComp) || qaComp.contains(caComp))) {
			artScore = 80;
		} else if (!qaTr.isEmpty() && !caTr.isEmpty()
			&& (caTr.contains(qaTr) || qaTr.contains(caTr))) {
			artScore = 70;
		} else if (!qaTok.isEmpty() && (double(artInter) / qaTok.size()) >= 0.5) {
			artScore = 55;
		} else if (qaTr.size() >= 6 && caTr.size() >= 4 && qaTr.left(4) == caTr.left(4)) {
			artScore = 45;
		} else if (q.strictArtist) {
			const auto exactMultiWord = (qtSet.size() >= 2)
				&& (recall >= 0.99)
				&& (prec >= 0.85)
				&& (targetDurSec == 0 || diff <= 30.);
			const auto exactTight = (recall >= 0.99)
				&& (prec >= 0.8)
				&& (targetDurSec > 0 && diff <= 4.);
			if (!exactMultiWord && !exactTight) {
				return -1;
			}
		}
	}

	auto score = int(recall * 100. + prec * 40.) + artScore;
	if (synced) {
		score += 60;
	}
	if (targetDurSec > 0 && candDurSec > 0.) {
		if (diff <= 3.) score += 60;
		else if (diff <= 8.) score += 35;
		else if (diff <= 16.) score += 15;
		else if (diff <= 26.) score += 5;
	}
	return score;
}

[[nodiscard]] QString FormatTime(crl::time ms) {
	const auto seconds = std::max(ms, crl::time(0)) / 1000;
	return u"%1:%2"_q
		.arg(seconds / 60)
		.arg(seconds % 60, 2, 10, QChar('0'));
}

[[nodiscard]] QColor Mix(QColor a, QColor b, float64 progress) {
	return QColor(
		anim::interpolate(a.red(), b.red(), progress),
		anim::interpolate(a.green(), b.green(), progress),
		anim::interpolate(a.blue(), b.blue(), progress));
}

[[nodiscard]] QColor NormalizeAccent(QColor color) {
	if (!color.isValid()) {
		return QColor(124, 108, 255);
	}
	const auto h = color.hslHue();
	const auto s = color.hslSaturation();
	const auto l = color.lightness();
	if (h < 0 || s < 35) {
		return QColor::fromHsl(
			std::max(st::windowBgActive->c.hslHue(), 0),
			std::clamp(st::windowBgActive->c.hslSaturation(), 150, 235),
			std::clamp(st::windowBgActive->c.lightness(), 132, 182));
	}
	return QColor::fromHsl(
		h,
		std::clamp(s, 155, 240),
		std::clamp(l, 132, 182));
}

[[nodiscard]] QColor ExtractCoverAccent(const QImage &cover) {
	if (cover.isNull()) {
		return NormalizeAccent(st::windowBgActive->c);
	}
	const auto tiny = cover.scaled(
		8,
		8,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	auto best = QColor();
	auto bestScore = -1.;
	for (auto y = 0; y < tiny.height(); ++y) {
		for (auto x = 0; x < tiny.width(); ++x) {
			const auto c = tiny.pixelColor(x, y);
			const auto sat = c.hsvSaturation();
			const auto val = c.value();
			if (sat < 42 || val < 52) {
				continue;
			}
			const auto score = sat * (0.35 + 0.65 * (val / 255.));
			if (score > bestScore) {
				bestScore = score;
				best = c;
			}
		}
	}
	return best.isValid()
		? NormalizeAccent(best)
		: NormalizeAccent(st::windowBgActive->c);
}

class View final : public Ui::RpWidget {
public:
	View(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

protected:
	int resizeGetHeight(int newWidth) override;
	void showEvent(QShowEvent *e) override;
	void hideEvent(QHideEvent *e) override;
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void contextMenuEvent(QContextMenuEvent *e) override;
	void wheelEvent(QWheelEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	void loadTrack();
	void restoreTrackCache();
	void checkCover();
	void applyCover(QImage image);
	void showCoverMenu(QPoint globalPos);
	void chooseCover();
	void resetCover();
	void updateEqTimer();
	void applyVolume(float64 value);
	void requestLyrics();
	void finishLyricsSearch();
	void resolveYouTube(int requestId, const QString &videoId, int sourceIndex);
	void startLyricsSearch(
		int requestId,
		const QString &rawTitle,
		const QString &rawPerformer,
		const QString &ytAuthor);
	void tryLyrics(
		int requestId,
		ParsedQuery query,
		std::vector<std::pair<QUrl, bool>> urls,
		int index,
		QJsonObject bestObject,
		int bestScore,
		int attempt = 0);
	void tryNetEase(int requestId, ParsedQuery query, QStringList queries, int index);
	void loadNetEaseLyric(
		int requestId,
		ParsedQuery query,
		QStringList remainingQueries,
		int nextQueryIndex,
		std::vector<NetEaseCandidate> candidates,
		int candidateIndex);
	void tryGenius(int requestId, ParsedQuery query, QStringList queries, int index);
	void loadGeniusPage(
		int requestId,
		ParsedQuery query,
		QStringList remainingQueries,
		int nextQueryIndex,
		std::vector<GeniusCandidate> candidates,
		int candidateIndex);
	void maybeLoadCover(
		int requestId,
		const QString &artist,
		const QString &title,
		const QString &directCoverUrl);
	void tryCoverItunes(
		int requestId,
		const QString &artist,
		const QString &title);
	void tryCoverDeezer(
		int requestId,
		const QString &artist,
		const QString &title);
	void tryCoverYandex(
		int requestId,
		const QString &artist,
		const QString &title,
		Fn<void()> onFail);
	void downloadCoverUrl(
		int requestId,
		const QString &url,
		Fn<void()> onFail);
	bool applyLyrics(
		const QJsonObject &object,
		bool requireCyrillic,
		bool fromCache = false);
	void layoutLines();
	void updateCurrentLine();
	void tickEqualizer();
	void seekTo(float64 progress);
	void paintCover(QPainter &p, const QColor &accent);
	void paintControls(QPainter &p, const QColor &accent);
	void paintLyrics(QPainter &p, const QColor &accent);
	[[nodiscard]] Button buttonAt(QPoint point, int *line = nullptr) const;
	[[nodiscard]] crl::time position() const;
	[[nodiscard]] crl::time length() const;
	[[nodiscard]] QRect coverRect() const;
	[[nodiscard]] QRect sliderRect() const;
	[[nodiscard]] QRect volumeRect() const;
	[[nodiscard]] QRect buttonRect(Button button) const;
	[[nodiscard]] QRect lyricsPanelRect() const;
	[[nodiscard]] QRect lyricsRect() const;

	const not_null<Window::SessionController*> _controller;
	const int _height = 0;
	const style::font _titleFont;
	const style::font _subtitleFont;
	const style::font _timeFont;
	const style::font _badgeFont;
	const style::font _lineFont;
	const style::font _currentFont;

	DocumentData *_document = nullptr;
	FullMsgId _context;
	std::shared_ptr<Data::DocumentMedia> _media;
	QString _cacheKey;
	crl::object_on_queue<QDir> _cache{ PlayerCacheDirectory() };
	QString _title;
	QString _performer;
	QString _rawFilename;
	QString _ytThumbnailUrl;
	bool _titleFromFilename = false;
	bool _customCover = false;
	bool _coverFromTelegram = false;
	bool _coverLookupStarted = false;
	QImage _cover;
	QColor _accent;
	QColor _wasAccent;
	Ui::Animations::Simple _colors;

	Media::Player::TrackState _state;
	bool _seeking = false;
	bool _volumeDragging = false;
	float64 _seekValue = 0.;
	Button _over = Button::None;
	Button _pressed = Button::None;
	int _overLine = -1;
	base::Timer _eqTimer;
	static constexpr int kEqBars = Media::Player::SongSpectrum::kBands;
	std::array<float, kEqBars> _eqBars = {};
	float _eqPeak = 0.16f;
	float _eqBassAvg = 0.08f;
	float _eqBeat = 0.f;
	float _eqWavePhase = 0.f;
	double _discAngle = 0.;
	crl::time _discTick = 0;

	QNetworkAccessManager *_network = nullptr;
	int _requestId = 0;
	Lyrics _lyrics = Lyrics::Loading;
	std::vector<Line> _lines;
	int _linesWidth = 0;
	int _linesHeight = 0;
	int _current = -1;
	float64 _scroll = 0.;
	float64 _scrollFrom = 0.;
	float64 _scrollTo = 0.;
	Ui::Animations::Simple _scrollAnimation;

};

View::View(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: RpWidget(parent)
, _controller(controller)
, _height(S(560))
, _titleFont(S(18), style::FontFlag::Bold, 0)
, _subtitleFont(S(13), style::FontFlags(), 0)
, _timeFont(S(11), style::FontFlags(), 0)
, _badgeFont(S(10), style::FontFlag::Bold, 0)
, _lineFont(S(15), style::FontFlags(), 0)
, _currentFont(S(16), style::FontFlag::Bold, 0)
, _accent(NormalizeAccent(st::windowBgActive->c))
, _wasAccent(_accent)
, _eqTimer([=] {
	tickEqualizer();
})
, _network(new QNetworkAccessManager(this)) {
	setMouseTracking(true);
	_eqBars.fill(0.14f);

	const auto instance = Media::Player::instance();
	instance->updatedNotifier(
	) | rpl::filter([](const Media::Player::TrackState &state) {
		return state.id.type() == Type::Song;
	}) | rpl::on_next([=](const Media::Player::TrackState &state) {
		_state = state;
		if (state.id.audio() != _document) {
			loadTrack();
		}
		updateEqTimer();
		updateCurrentLine();
		update(0, 0, lyricsPanelRect().x(), height());
	}, lifetime());

	instance->trackChanged(
	) | rpl::filter(
		rpl::mappers::_1 == Type::Song
	) | rpl::on_next([=] {
		loadTrack();
	}, lifetime());

	controller->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		checkCover();
	}, lifetime());

	Core::App().settings().songVolumeChanges(
	) | rpl::on_next([=] {
		update();
	}, lifetime());

	_state = instance->getState(Type::Song);
	loadTrack();
	updateEqTimer();
}

int View::resizeGetHeight(int newWidth) {
	_linesWidth = 0;
	return _height;
}

void View::showEvent(QShowEvent *e) {
	Ui::RpWidget::showEvent(e);
	updateEqTimer();
}

void View::hideEvent(QHideEvent *e) {
	_eqTimer.cancel();
	_discTick = 0;
	Ui::RpWidget::hideEvent(e);
}

crl::time View::length() const {
	if (_state.length > 0 && _state.frequency > 0) {
		return _state.length * 1000 / _state.frequency;
	}
	return _document ? _document->duration() : 0;
}

crl::time View::position() const {
	if (_seeking) {
		return crl::time(_seekValue * length());
	}
	return (_state.frequency > 0)
		? (_state.position * 1000 / _state.frequency)
		: 0;
}

void View::updateEqTimer() {
	if (!isVisible()) {
		_eqTimer.cancel();
		_discTick = 0;
	} else if (Media::Player::ShowPauseIcon(_state.state)) {
		if (!_eqTimer.isActive()) {
			_eqTimer.callEach(25);
		}
	} else {
		_discTick = 0;
	}
}

void View::tickEqualizer() {
	if (window()->isMinimized()) {
		_discTick = 0;
		return;
	}
	const auto playing = Media::Player::ShowPauseIcon(_state.state);
	if (playing) {
		const auto now = crl::now();
		if (_discTick && !anim::Disabled() && isVisible()) {
			_discAngle = std::fmod(_discAngle + (now - _discTick) * 0.03, 360.);
		}
		_discTick = now;
		const auto mixer = Media::Player::mixer();
		const auto spec = mixer
			? mixer->currentSongSpectrum()
			: Media::Player::SongSpectrum();
		if (spec.active) {
			auto frameMax = 0.f;
			for (const auto value : spec.bands) {
				if (value > frameMax) {
					frameMax = value;
				}
			}
			_eqPeak = std::max(0.06f, std::max(frameMax, _eqPeak * 0.985f));
			const auto bassNorm = spec.bass / _eqPeak;
			const auto onset = std::max(0.f, bassNorm - _eqBassAvg * 1.15f);
			_eqBassAvg = _eqBassAvg * 0.86f + bassNorm * 0.14f;
			if (onset > 0.06f) {
				_eqBeat = std::min(1.f, std::max(_eqBeat, onset * 2.4f));
			} else {
				_eqBeat *= 0.78f;
			}
			std::array<float, kEqBars> smoothed = {};
			for (auto i = 0; i < kEqBars; ++i) {
				const auto prev = spec.bands[std::max(0, i - 1)];
				const auto cur = spec.bands[i];
				const auto next = spec.bands[std::min(kEqBars - 1, i + 1)];
				smoothed[i] = prev * 0.16f + cur * 0.68f + next * 0.16f;
			}
			for (auto i = 0; i < kEqBars; ++i) {
				const auto pos = float(i) / float(kEqBars - 1);
				const auto beatWeight = 0.36f * (1.f - pos * 0.55f);
				const auto normalized = std::clamp(smoothed[i] / _eqPeak, 0.f, 1.35f);
				const auto shaped = std::pow(std::min(normalized, 1.f), 0.70f);
				const auto target = std::clamp(
					0.12f + shaped * 0.82f + _eqBeat * beatWeight,
					0.12f,
					1.f);
				const auto rate = (target > _eqBars[i]) ? 0.68f : 0.22f;
				_eqBars[i] += (target - _eqBars[i]) * rate;
			}
		} else {
			_eqBeat *= 0.82f;
			for (auto &bar : _eqBars) {
				bar += (0.14f - bar) * 0.22f;
			}
		}
		_eqWavePhase += 0.036f + _eqBeat * 0.065f;
		if (_eqWavePhase > 6283.185f) {
			_eqWavePhase -= 6283.185f;
		}
	} else {
		_eqBeat *= 0.75f;
		auto settled = (_eqBeat < 0.01f);
		for (auto &bar : _eqBars) {
			bar += (0.14f - bar) * 0.25f;
			if (std::abs(bar - 0.14f) > 0.005f) {
				settled = false;
			}
		}
		if (settled) {
			_eqBeat = 0.f;
			_eqBars.fill(0.14f);
			_eqTimer.cancel();
		}
	}
	const auto margin = S(64);
	update(coverRect().adjusted(-margin, -margin, margin, margin));
}

void View::applyVolume(float64 value) {
	const auto clamped = std::clamp(value, 0., 1.);
	auto &settings = Core::App().settings();
	settings.setSongVolume(clamped);
	if (clamped > 0.) {
		settings.setRememberedSongVolume(clamped);
	}
	Core::App().saveSettingsDelayed();
	Media::Player::mixer()->setSongVolume(clamped);
	update();
}

void View::loadTrack() {
	const auto current = Media::Player::instance()->current(Type::Song);
	const auto document = current.audio();
	if (document == _document && current.contextId() == _context) {
		return;
	}
	_document = document;
	_context = current.contextId();
	_cacheKey = (document && document->id)
		? QString::number(document->session().uniqueId()) + '_'
			+ QString::number(document->id)
		: QString();
	_media = nullptr;
	_title = QString();
	_performer = QString();
	_rawFilename = QString();
	_ytThumbnailUrl = QString();
	_titleFromFilename = false;
	_lyrics = Lyrics::Loading;
	_lines.clear();
	_linesWidth = _linesHeight = 0;
	_current = -1;
	_scrollAnimation.stop();
	_scroll = _scrollFrom = _scrollTo = 0.;
	_eqPeak = 0.16f;
	_eqBassAvg = 0.08f;
	_eqBeat = 0.f;
	_discAngle = 0.;
	_discTick = 0;
	_pressed = Button::None;
	if (document) {
		_rawFilename = document->filename();
		const auto dot = _rawFilename.lastIndexOf('.');
		if (dot > 0) {
			_rawFilename = _rawFilename.left(dot);
		}
	}
	if (const auto song = document ? document->song() : nullptr) {
		_title = song->title;
		_performer = song->performer;
	}
	if (document && _title.isEmpty()) {
		_title = _rawFilename;
		_titleFromFilename = true;
	}
	if (_performer.isEmpty()) {
		const auto split = _title.indexOf(u" - "_q);
		if (split > 0) {
			_performer = _title.mid(0, split).trimmed();
			_title = _title.mid(split + 3).trimmed();
		}
	}
	if (document) {
		_media = document->createMediaView();
	}
	restoreTrackCache();
	updateEqTimer();
	update();
}

void View::restoreTrackCache() {
	const auto requestId = ++_requestId;
	_customCover = false;
	_coverFromTelegram = false;
	applyCover({});
	const auto done = crl::guard(this, [=](
			QImage image,
			bool custom,
			const QJsonObject &lyrics) {
		if (requestId != _requestId) {
			return;
		}
		if (!_customCover && (custom || !_coverFromTelegram)) {
			_customCover = custom;
			if (!image.isNull()) {
				applyCover(std::move(image));
			}
		}
		if (_media && !_customCover) {
			_media->thumbnailWanted(Data::FileOriginMessage(_context));
			checkCover();
		}
		if (applyLyrics(lyrics, false, true) && LooksOpaqueId(_title)) {
			_title = lyrics.value(u"title"_q).toString(_title);
			_performer = lyrics.value(u"performer"_q).toString(_performer);
		}
		requestLyrics();
	});
	if (_cacheKey.isEmpty()) {
		done(QImage(), false, QJsonObject());
		return;
	}
	const auto key = _cacheKey;
	const auto manual = CoverPath(key, true);
	_cache.with([=](const QDir &directory) {
		auto image = ReadPlayerCover(manual);
		const auto custom = !image.isNull();
		if (!custom) {
			image = ReadPlayerCover(directory.filePath(key + u".png"_q));
		}
		const auto lyrics = QJsonDocument::fromJson(ReadPlayerFile(
			directory.filePath(key + u".json"_q),
			kLyricsFileLimit)).object();
		crl::on_main([=, image = std::move(image)]() mutable {
			done(std::move(image), custom, lyrics);
		});
	});
}

void View::checkCover() {
	if (!_media || _customCover || _coverFromTelegram) {
		return;
	}
	if (const auto image = _media->thumbnail();
			image && !image->original().isNull()) {
		_coverFromTelegram = true;
		applyCover(image->original());
	}
}

void View::applyCover(QImage image) {
	_wasAccent = Mix(_wasAccent, _accent, _colors.value(1.));
	if (image.isNull()) {
		_cover = QImage();
		_accent = NormalizeAccent(st::windowBgActive->c);
	} else {
		_cover = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
		_accent = ExtractCoverAccent(_cover);
	}
	_colors.stop();
	_colors.start([=] { update(); }, 0., 1., 420, anim::easeOutCirc);
}

void View::showCoverMenu(QPoint globalPos) {
	if (_cacheKey.isEmpty()) {
		return;
	}
	const auto key = _cacheKey;
	const auto menu = new Ui::PopupMenu(this, st::popupMenuWithIcons);
	menu->addAction(u"Выбрать изображение…"_q, [=] {
		if (key == _cacheKey) {
			chooseCover();
		}
	}, &st::menuIconPhoto);
	if (_customCover) {
		menu->addAction(u"Вернуть автоматическую обложку"_q, [=] {
			if (key == _cacheKey) {
				resetCover();
			}
		}, &st::menuIconRestore);
	}
	menu->popup(globalPos);
}

void View::chooseCover() {
	const auto key = _cacheKey;
	FileDialog::GetOpenPath(
		this,
		tr::lng_choose_image(tr::now),
		FileDialog::ImagesOrAllFilter(),
		crl::guard(this, [=](const FileDialog::OpenResult &result) {
			auto image = Images::Read({
				.path = result.paths.value(0),
				.content = result.remoteContent,
				.maxSize = kCoverSize,
			}).image;
			if (image.isNull()) {
				_controller->showToast(u"Не удалось открыть изображение"_q);
				return;
			}
			if (!SavePlayerCover(CoverPath(key, true), image)) {
				_controller->showToast(u"Не удалось сохранить обложку"_q);
				return;
			}
			if (key == _cacheKey) {
				_customCover = true;
				applyCover(std::move(image));
			}
		}));
}

void View::resetCover() {
	const auto path = CoverPath(_cacheKey, true);
	if (!QFile::remove(path) && QFile::exists(path)) {
		_controller->showToast(u"Не удалось убрать свою обложку"_q);
		return;
	}
	restoreTrackCache();
}

void View::requestLyrics() {
	const auto requestId = ++_requestId;
	_coverLookupStarted = false;
	if (!_lines.empty() && !_cover.isNull()) {
		return;
	}
	if (_lines.empty()) {
		_lyrics = Lyrics::Loading;
	}
	if (_title.isEmpty() && _rawFilename.isEmpty()) {
		finishLyricsSearch();
		return;
	}
	if (_titleFromFilename || LooksOpaqueId(_title)) {
		const auto ytId = ExtractYouTubeId(!_rawFilename.isEmpty() ? _rawFilename : _title);
		if (!ytId.isEmpty()) {
			resolveYouTube(requestId, ytId, 0);
			return;
		}
		if (LooksOpaqueId(_title)) {
			finishLyricsSearch();
			return;
		}
	}
	startLyricsSearch(requestId, _title, _performer, QString());
}

void View::finishLyricsSearch() {
	if (_lyrics == Lyrics::Loading) {
		_lyrics = Lyrics::None;
		update();
	}
}

void View::resolveYouTube(int requestId, const QString &videoId, int sourceIndex) {
	if (sourceIndex >= 2) {
		if (LooksOpaqueId(_title)) {
			finishLyricsSearch();
			return;
		}
		startLyricsSearch(requestId, _title, _performer, QString());
		return;
	}
	auto url = (sourceIndex == 0)
		? QUrl(u"https://noembed.com/embed?url=https://www.youtube.com/watch?v="_q + videoId)
		: QUrl(u"https://www.youtube.com/oembed?url=https://www.youtube.com/watch?v="_q + videoId + u"&format=json"_q);
	auto request = MakeLyricsRequest(url, u"Mozilla/5.0"_q, 4000);
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId) {
			return;
		}
		const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
		const auto ytTitle = obj.value(u"title"_q).toString().trimmed();
		const auto hasError = obj.contains(u"error"_q) && !obj.value(u"error"_q).toString().isEmpty();
		if (!ytTitle.isEmpty() && !hasError) {
			_ytThumbnailUrl = obj.value(u"thumbnail_url"_q).toString().trimmed();
			auto ytAuthor = obj.value(u"author_name"_q).toString().trimmed();
			static const auto topicRe = QRegularExpression(
				u"\\s*-\\s*Topic$"_q,
				QRegularExpression::CaseInsensitiveOption);
			ytAuthor.replace(topicRe, QString());
			ytAuthor = ytAuthor.trimmed();
			if (LooksOpaqueId(_title)) {
				const auto parsed = ParseTrackQuery(ytTitle, QString(), _rawFilename, ytAuthor);
				if (!parsed.title.isEmpty()) {
					_title = parsed.title;
				}
				if (_performer.isEmpty() && !parsed.artist.isEmpty()) {
					_performer = parsed.artist;
				}
				update();
			}
			startLyricsSearch(requestId, ytTitle, QString(), ytAuthor);
			return;
		}
		resolveYouTube(requestId, videoId, sourceIndex + 1);
	});
}

void View::startLyricsSearch(
		int requestId,
		const QString &rawTitle,
		const QString &rawPerformer,
		const QString &ytAuthor) {
	const auto parsed = ParseTrackQuery(rawTitle, rawPerformer, _rawFilename, ytAuthor);
	if (parsed.title.isEmpty()) {
		finishLyricsSearch();
		return;
	}
	maybeLoadCover(requestId, parsed.firstArtist, parsed.title, QString());
	auto urls = std::vector<std::pair<QUrl, bool>>();
	auto seen = std::set<QString>();
	const auto add = [&](
			const QString &path,
			std::vector<std::pair<QString, QString>> items,
			bool single) {
		auto query = QUrlQuery();
		for (const auto &[key, value] : items) {
			if (!value.isEmpty()) {
				query.addQueryItem(key, value);
			}
		}
		auto url = QUrl(u"https://lrclib.net/api/"_q + path);
		url.setQuery(query);
		const auto key = url.toString();
		if (seen.insert(key).second) {
			urls.emplace_back(url, single);
		}
	};
	if (!parsed.firstArtist.isEmpty()) {
		add(u"search"_q, {
			{ u"q"_q, (parsed.firstArtist + ' ' + parsed.title).trimmed() },
		}, false);
	}
	if (!parsed.titleParen.isEmpty()) {
		add(u"search"_q, {
			{ u"q"_q, (parsed.firstArtist + ' ' + parsed.titleParen).trimmed() },
		}, false);
	}
	add(u"search"_q, { { u"track_name"_q, parsed.title } }, false);
	if (parsed.firstArtist.isEmpty()) {
		add(u"search"_q, { { u"q"_q, parsed.title } }, false);
	}
	tryLyrics(requestId, parsed, std::move(urls), 0, QJsonObject(), -1);
}

void View::tryLyrics(
		int requestId,
		ParsedQuery query,
		std::vector<std::pair<QUrl, bool>> urls,
		int index,
		QJsonObject bestObject,
		int bestScore,
		int attempt) {
	if (index >= int(urls.size())) {
		if (bestScore >= 140 && applyLyrics(bestObject, query.requireCyrillic)) {
			maybeLoadCover(
				requestId,
				bestObject.value(u"artistName"_q).toString(),
				bestObject.value(u"trackName"_q).toString(),
				QString());
			return;
		}
		auto neQueries = QStringList();
		if (!query.firstArtist.isEmpty()) {
			neQueries.push_back((query.firstArtist + ' ' + query.title).trimmed());
		}
		if (!neQueries.contains(query.title)) {
			neQueries.push_back(query.title);
		}
		tryNetEase(requestId, query, neQueries, 0);
		return;
	}
	auto request = MakeLyricsRequest(urls[index].first, u"TriangleGram"_q, 4500);
	const auto single = urls[index].second;
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId) {
			return;
		}
		const auto status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const auto err = reply->error();
		const auto retryable = (status == 503 || status == 429)
			&& err != QNetworkReply::NoError;
		if (retryable && attempt < 1) {
			base::call_delayed(800, this, [=] {
				if (requestId == _requestId) {
					tryLyrics(requestId, query, urls, index, bestObject, bestScore, attempt + 1);
				}
			});
			return;
		}
		if (IsTimeoutError(err)) {
			tryLyrics(requestId, query, urls, int(urls.size()), bestObject, bestScore);
			return;
		}
		const auto document = QJsonDocument::fromJson(reply->readAll());
		const auto duration = int(std::round(length() / 1000.));
		auto nextBest = bestObject;
		auto nextScore = bestScore;
		const auto consider = [&](const QJsonObject &object) {
			const auto syncedText = object.value(u"syncedLyrics"_q).toString();
			const auto plainText = object.value(u"plainLyrics"_q).toString();
			const auto lyr = !syncedText.isEmpty() ? syncedText : plainText;
			if (!LyricsMatchesLanguage(lyr, query.requireCyrillic)) {
				return;
			}
			const auto score = ScoreCandidate(
				query,
				object.value(u"artistName"_q).toString(),
				object.value(u"trackName"_q).toString(),
				object.value(u"duration"_q).toDouble(),
				duration,
				!syncedText.isEmpty());
			if (score > nextScore) {
				nextScore = score;
				nextBest = object;
			}
		};
		if (single) {
			consider(document.object());
		} else {
			for (const auto &entry : document.array()) {
				consider(entry.toObject());
			}
		}
		if (nextScore >= 220 && applyLyrics(nextBest, query.requireCyrillic)) {
			maybeLoadCover(
				requestId,
				nextBest.value(u"artistName"_q).toString(),
				nextBest.value(u"trackName"_q).toString(),
				QString());
			return;
		}
		tryLyrics(requestId, query, urls, index + 1, nextBest, nextScore);
	});
}

void View::tryNetEase(
		int requestId,
		ParsedQuery query,
		QStringList queries,
		int index) {
	if (index >= queries.size()) {
		auto geniusQueries = QStringList();
		if (!query.coverArtist.isEmpty()) {
			geniusQueries.push_back((query.coverArtist + ' ' + query.title).trimmed());
		}
		if (!query.firstArtist.isEmpty()) {
			const auto q1 = (query.firstArtist + ' ' + query.title).trimmed();
			if (!geniusQueries.contains(q1)) {
				geniusQueries.push_back(q1);
			}
		}
		if (!geniusQueries.contains(query.title)) {
			geniusQueries.push_back(query.title);
		}
		tryGenius(requestId, query, geniusQueries, 0);
		return;
	}
	auto urlQuery = QUrlQuery();
	urlQuery.addQueryItem(u"s"_q, queries[index]);
	urlQuery.addQueryItem(u"type"_q, u"1"_q);
	urlQuery.addQueryItem(u"limit"_q, u"8"_q);
	auto url = QUrl(u"https://music.163.com/api/search/get"_q);
	url.setQuery(urlQuery);
	auto request = MakeLyricsRequest(url, u"Mozilla/5.0"_q, 4000);
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId) {
			return;
		}
		if (IsTimeoutError(reply->error())) {
			tryNetEase(requestId, query, queries, queries.size());
			return;
		}
		const auto songs = QJsonDocument::fromJson(reply->readAll()).object(
		).value(u"result"_q).toObject().value(u"songs"_q).toArray();
		const auto duration = int(std::round(length() / 1000.));
		auto scored = std::vector<std::pair<int, NetEaseCandidate>>();
		for (const auto &entry : songs) {
			const auto song = entry.toObject();
			auto artists = QStringList();
			for (const auto &a : song.value(u"artists"_q).toArray()) {
				const auto name = a.toObject().value(u"name"_q).toString();
				if (!name.isEmpty()) {
					artists.push_back(name);
				}
			}
			const auto artistStr = artists.join(u", "_q);
			const auto titleStr = song.value(u"name"_q).toString();
			const auto score = ScoreCandidate(
				query,
				artistStr,
				titleStr,
				song.value(u"duration"_q).toDouble() / 1000.,
				duration,
				true);
			if (score >= 140) {
				auto pic = song.value(u"album"_q).toObject().value(u"picUrl"_q).toString();
				if (pic.contains(u"109951165647004069"_q)) {
					pic.clear();
				}
				scored.push_back({
					score,
					NetEaseCandidate{
						.id = qint64(song.value(u"id"_q).toDouble()),
						.artist = artistStr,
						.title = titleStr,
						.coverUrl = pic,
					},
				});
			}
		}
		std::sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) {
			return a.first > b.first;
		});
		auto candidates = std::vector<NetEaseCandidate>();
		for (auto i = 0; i < int(scored.size()) && i < 3; ++i) {
			if (scored[i].second.id > 0) {
				candidates.push_back(std::move(scored[i].second));
			}
		}
		if (!candidates.empty()) {
			loadNetEaseLyric(requestId, query, queries, index + 1, std::move(candidates), 0);
		} else {
			tryNetEase(requestId, query, queries, index + 1);
		}
	});
}

void View::loadNetEaseLyric(
		int requestId,
		ParsedQuery query,
		QStringList remainingQueries,
		int nextQueryIndex,
		std::vector<NetEaseCandidate> candidates,
		int candidateIndex) {
	if (candidateIndex >= int(candidates.size())) {
		tryNetEase(requestId, query, remainingQueries, nextQueryIndex);
		return;
	}
	const auto &cand = candidates[candidateIndex];
	auto url = QUrl(u"https://music.163.com/api/song/lyric"_q);
	auto urlQuery = QUrlQuery();
	urlQuery.addQueryItem(u"id"_q, QString::number(cand.id));
	urlQuery.addQueryItem(u"lv"_q, u"1"_q);
	url.setQuery(urlQuery);
	auto request = MakeLyricsRequest(url, u"Mozilla/5.0"_q, 4000);
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId) {
			return;
		}
		if (IsTimeoutError(reply->error())) {
			tryNetEase(requestId, query, remainingQueries, remainingQueries.size());
			return;
		}
		const auto lyric = QJsonDocument::fromJson(reply->readAll()).object(
		).value(u"lrc"_q).toObject().value(u"lyric"_q).toString();
		auto object = QJsonObject();
		object.insert(u"syncedLyrics"_q, lyric);
		if (!lyric.isEmpty() && applyLyrics(object, query.requireCyrillic)) {
			maybeLoadCover(
				requestId,
				candidates[candidateIndex].artist,
				candidates[candidateIndex].title,
				candidates[candidateIndex].coverUrl);
			return;
		}
		loadNetEaseLyric(requestId, query, remainingQueries, nextQueryIndex, candidates, candidateIndex + 1);
	});
}

void View::tryGenius(
		int requestId,
		ParsedQuery query,
		QStringList queries,
		int index) {
	if (index >= queries.size()) {
		finishLyricsSearch();
		return;
	}
	auto url = QUrl(u"https://genius.com/api/search/song"_q);
	auto urlQuery = QUrlQuery();
	urlQuery.addQueryItem(u"q"_q, queries[index]);
	url.setQuery(urlQuery);
	auto request = MakeLyricsRequest(
		url,
		u"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36"_q,
		5000);
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId) {
			return;
		}
		if (IsTimeoutError(reply->error())) {
			finishLyricsSearch();
			return;
		}
		const auto sections = QJsonDocument::fromJson(reply->readAll()).object(
		).value(u"response"_q).toObject().value(u"sections"_q).toArray();
		auto scored = std::vector<std::pair<int, GeniusCandidate>>();
		auto effectiveQuery = query;
		if (!query.coverArtist.isEmpty() && index == 0) {
			effectiveQuery.artist = query.coverArtist;
			effectiveQuery.firstArtist = FirstArtist(query.coverArtist);
		}
		for (const auto &sec : sections) {
			for (const auto &hit : sec.toObject().value(u"hits"_q).toArray()) {
				const auto res = hit.toObject().value(u"result"_q).toObject();
				const auto songUrl = res.value(u"url"_q).toString();
				if (songUrl.isEmpty()) {
					continue;
				}
				const auto artistStr = res.value(u"artist_names"_q).toString();
				const auto titleStr = res.value(u"title"_q).toString();
				const auto score = ScoreCandidate(
					effectiveQuery,
					artistStr,
					titleStr,
					0.,
					0,
					false);
				if (score >= 120) {
					auto cover = res.value(u"song_art_image_url"_q).toString();
					if (cover.isEmpty() || cover.contains(u"default_cover_image"_q)) {
						cover = res.value(u"header_image_thumbnail_url"_q).toString();
					}
					if (cover.contains(u"default_cover_image"_q)) {
						cover.clear();
					}
					scored.push_back({
						score,
						GeniusCandidate{
							.url = songUrl,
							.artist = artistStr,
							.title = titleStr,
							.coverUrl = cover,
						},
					});
				}
			}
		}
		std::sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) {
			return a.first > b.first;
		});
		auto candidates = std::vector<GeniusCandidate>();
		auto seenUrls = QStringList();
		for (auto i = 0; i < int(scored.size()) && int(candidates.size()) < 2; ++i) {
			if (!seenUrls.contains(scored[i].second.url)) {
				seenUrls.push_back(scored[i].second.url);
				candidates.push_back(std::move(scored[i].second));
			}
		}
		if (!candidates.empty()) {
			loadGeniusPage(requestId, query, queries, index + 1, std::move(candidates), 0);
		} else {
			tryGenius(requestId, query, queries, index + 1);
		}
	});
}

void View::loadGeniusPage(
		int requestId,
		ParsedQuery query,
		QStringList remainingQueries,
		int nextQueryIndex,
		std::vector<GeniusCandidate> candidates,
		int candidateIndex) {
	if (candidateIndex >= int(candidates.size())) {
		tryGenius(requestId, query, remainingQueries, nextQueryIndex);
		return;
	}
	auto request = MakeLyricsRequest(
		QUrl(candidates[candidateIndex].url),
		u"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36"_q,
		5000);
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId) {
			return;
		}
		const auto page = QString::fromUtf8(reply->readAll());
		const auto plain = ExtractGeniusLyrics(page);
		auto object = QJsonObject();
		object.insert(u"plainLyrics"_q, plain);
		if (!plain.isEmpty() && applyLyrics(object, query.requireCyrillic)) {
			maybeLoadCover(
				requestId,
				candidates[candidateIndex].artist,
				candidates[candidateIndex].title,
				candidates[candidateIndex].coverUrl);
			return;
		}
		loadGeniusPage(requestId, query, remainingQueries, nextQueryIndex, candidates, candidateIndex + 1);
	});
}

void View::maybeLoadCover(
		int requestId,
		const QString &artist,
		const QString &title,
		const QString &directCoverUrl) {
	if (requestId != _requestId || !_cover.isNull()) {
		return;
	}
	const auto art = FirstArtist(CleanCore(artist.isEmpty() ? _performer : artist));
	const auto ttl = CleanCore(title.isEmpty() ? _title : title);
	const auto startLookup = [=] {
		if (_coverLookupStarted || ttl.isEmpty()) {
			return;
		}
		if (art.isEmpty()) {
			if (!_ytThumbnailUrl.isEmpty()) {
				downloadCoverUrl(requestId, _ytThumbnailUrl, nullptr);
			}
			return;
		}
		_coverLookupStarted = true;
		if (HasCyrillic(art) || HasCyrillic(ttl)) {
			tryCoverYandex(requestId, art, ttl, [=] {
				tryCoverItunes(requestId, art, ttl);
			});
		} else {
			tryCoverItunes(requestId, art, ttl);
		}
	};
	if (!directCoverUrl.isEmpty()) {
		downloadCoverUrl(requestId, directCoverUrl, startLookup);
	} else {
		startLookup();
	}
}

void View::tryCoverItunes(
		int requestId,
		const QString &artist,
		const QString &title) {
	if (requestId != _requestId || !_cover.isNull()) {
		return;
	}
	const auto term = (artist + ' ' + title).trimmed();
	if (term.isEmpty()) {
		if (!_ytThumbnailUrl.isEmpty()) {
			downloadCoverUrl(requestId, _ytThumbnailUrl, nullptr);
		}
		return;
	}
	auto url = QUrl(u"https://itunes.apple.com/search"_q);
	auto query = QUrlQuery();
	query.addQueryItem(u"term"_q, term);
	query.addQueryItem(u"media"_q, u"music"_q);
	query.addQueryItem(u"entity"_q, u"song"_q);
	query.addQueryItem(u"limit"_q, u"5"_q);
	url.setQuery(query);
	auto request = MakeLyricsRequest(url, u"Mozilla/5.0"_q, 4000);
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId || !_cover.isNull()) {
			return;
		}
		auto pq = ParsedQuery();
		pq.artist = artist;
		pq.firstArtist = FirstArtist(artist);
		pq.title = CleanCore(title);
		if (pq.title.isEmpty()) {
			pq.title = title;
		}
		pq.strictArtist = !pq.firstArtist.isEmpty();
		const auto duration = int(std::round(length() / 1000.));
		const auto results = QJsonDocument::fromJson(reply->readAll()).object(
		).value(u"results"_q).toArray();
		auto bestScore = -1;
		auto bestUrl = QString();
		for (const auto &entry : results) {
			const auto obj = entry.toObject();
			const auto artUrl = obj.value(u"artworkUrl100"_q).toString();
			if (artUrl.isEmpty()) {
				continue;
			}
			const auto score = ScoreCandidate(
				pq,
				obj.value(u"artistName"_q).toString(),
				obj.value(u"trackName"_q).toString(),
				obj.value(u"trackTimeMillis"_q).toDouble() / 1000.,
				duration,
				false);
			if (score > bestScore) {
				bestScore = score;
				bestUrl = artUrl;
			}
		}
		if (bestScore >= 120 && !bestUrl.isEmpty()) {
			bestUrl.replace(u"100x100"_q, u"600x600"_q);
			downloadCoverUrl(requestId, bestUrl, [=] {
				tryCoverDeezer(requestId, artist, title);
			});
			return;
		}
		tryCoverDeezer(requestId, artist, title);
	});
}

void View::tryCoverDeezer(
		int requestId,
		const QString &artist,
		const QString &title) {
	if (requestId != _requestId || !_cover.isNull()) {
		return;
	}
	const auto term = (artist + ' ' + title).trimmed();
	if (term.isEmpty()) {
		if (!_ytThumbnailUrl.isEmpty()) {
			downloadCoverUrl(requestId, _ytThumbnailUrl, nullptr);
		}
		return;
	}
	auto url = QUrl(u"https://api.deezer.com/search"_q);
	auto query = QUrlQuery();
	query.addQueryItem(u"q"_q, term);
	query.addQueryItem(u"limit"_q, u"5"_q);
	url.setQuery(query);
	auto request = MakeLyricsRequest(url, u"Mozilla/5.0"_q, 4000);
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId || !_cover.isNull()) {
			return;
		}
		auto pq = ParsedQuery();
		pq.artist = artist;
		pq.firstArtist = FirstArtist(artist);
		pq.title = CleanCore(title);
		if (pq.title.isEmpty()) {
			pq.title = title;
		}
		pq.strictArtist = !pq.firstArtist.isEmpty();
		const auto duration = int(std::round(length() / 1000.));
		const auto results = QJsonDocument::fromJson(reply->readAll()).object(
		).value(u"data"_q).toArray();
		auto bestScore = -1;
		auto bestUrl = QString();
		for (const auto &entry : results) {
			const auto obj = entry.toObject();
			const auto album = obj.value(u"album"_q).toObject();
			auto artUrl = album.value(u"cover_big"_q).toString();
			if (artUrl.isEmpty()) {
				artUrl = album.value(u"cover_medium"_q).toString();
			}
			if (artUrl.isEmpty()) {
				continue;
			}
			const auto score = ScoreCandidate(
				pq,
				obj.value(u"artist"_q).toObject().value(u"name"_q).toString(),
				obj.value(u"title"_q).toString(),
				obj.value(u"duration"_q).toDouble(),
				duration,
				false);
			if (score > bestScore) {
				bestScore = score;
				bestUrl = artUrl;
			}
		}
		if (bestScore >= 120 && !bestUrl.isEmpty()) {
			downloadCoverUrl(requestId, bestUrl, [=] {
				if (!_ytThumbnailUrl.isEmpty()) {
					downloadCoverUrl(requestId, _ytThumbnailUrl, nullptr);
				}
			});
			return;
		}
		if (!_ytThumbnailUrl.isEmpty()) {
			downloadCoverUrl(requestId, _ytThumbnailUrl, nullptr);
		}
	});
}

void View::tryCoverYandex(
		int requestId,
		const QString &artist,
		const QString &title,
		Fn<void()> onFail) {
	if (requestId != _requestId || !_cover.isNull()) {
		return;
	}
	auto url = QUrl(u"https://api.music.yandex.net/search"_q);
	auto query = QUrlQuery();
	query.addQueryItem(u"text"_q, artist + ' ' + title);
	query.addQueryItem(u"type"_q, u"track"_q);
	query.addQueryItem(u"page"_q, u"0"_q);
	url.setQuery(query);
	const auto reply = _network->get(MakeLyricsRequest(url, u"TriangleGram"_q, 4000));
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId || !_cover.isNull()) {
			return;
		}
		const auto tracks = QJsonDocument::fromJson(reply->readAll()).object()
			.value(u"result"_q).toObject()
			.value(u"tracks"_q).toObject()
			.value(u"results"_q).toArray();
		const auto artistKey = CoverArtistKey(artist);
		const auto titleKey = NormCompact(title);
		const auto duration = length();
		constexpr auto kDurationTolerance = crl::time(12000);
		auto bestDifference = kDurationTolerance + 1;
		auto bestUrl = QUrl();
		for (const auto &entry : tracks) {
			const auto track = entry.toObject();
			if (NormCompact(track.value(u"title"_q).toString()) != titleKey) {
				continue;
			}
			const auto artists = track.value(u"artists"_q).toArray();
			const auto matchesArtist = std::any_of(
				artists.begin(),
				artists.end(),
				[&](const auto &entry) {
					return CoverArtistKey(
						entry.toObject().value(u"name"_q).toString()) == artistKey;
				});
			if (!matchesArtist) {
				continue;
			}
			const auto trackDuration = crl::time(track.value(u"durationMs"_q).toDouble());
			const auto difference = (duration > 0 && trackDuration > 0)
				? std::abs(trackDuration - duration)
				: kDurationTolerance;
			if (difference >= bestDifference) {
				continue;
			}
			auto coverUri = track.value(u"coverUri"_q).toString();
			const auto cover = QUrl(u"https://"_q + coverUri.replace(u"%%"_q, u"600x600"_q));
			if (cover.host() == u"avatars.yandex.net"_q && !cover.path().isEmpty()) {
				bestDifference = difference;
				bestUrl = cover;
			}
		}
		if (bestUrl.isEmpty()) {
			onFail();
		} else {
			downloadCoverUrl(requestId, bestUrl.toString(), onFail);
		}
	});
}

void View::downloadCoverUrl(
		int requestId,
		const QString &url,
		Fn<void()> onFail) {
	if (requestId != _requestId || !_cover.isNull() || url.isEmpty()) {
		return;
	}
	auto request = MakeLyricsRequest(
		QUrl(url),
		u"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36"_q,
		5000);
	const auto reply = _network->get(request);
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (requestId != _requestId || !_cover.isNull()) {
			return;
		}
		if (reply->error() == QNetworkReply::NoError
			&& reply->bytesAvailable() <= Images::kReadBytesLimit) {
			auto image = Images::Read({
				.content = reply->readAll(),
				.maxSize = kCoverSize,
			}).image;
			if (image.width() >= 64 && image.height() >= 64) {
				if (!_cacheKey.isEmpty()) {
					const auto path = CoverPath(_cacheKey, false);
					_cache.with([path, image](const QDir &directory) {
						if (SavePlayerCover(path, image)) {
							TrimPlayerCache(directory);
						}
					});
				}
				applyCover(std::move(image));
				return;
			}
		}
		if (onFail) {
			onFail();
		}
	});
}

bool View::applyLyrics(
		const QJsonObject &object,
		bool requireCyrillic,
		bool fromCache) {
	const auto synced = object.value(u"syncedLyrics"_q).toString();
	const auto plain = object.value(u"plainLyrics"_q).toString();
	auto lines = std::vector<Line>();
	if (!synced.isEmpty() && LyricsMatchesLanguage(synced, requireCyrillic)) {
		lines = ParseSynced(synced);
	}
	const auto lyrics = lines.empty() ? Lyrics::Plain : Lyrics::Synced;
	if (lines.empty() && !plain.trimmed().isEmpty()
		&& LyricsMatchesLanguage(plain, requireCyrillic)) {
		for (const auto &text : plain.split('\n')) {
			lines.push_back({ .time = -1, .text = text.trimmed() });
		}
	}
	if (lines.empty()) {
		return false;
	}
	if (_lyrics == Lyrics::Synced || _lyrics == lyrics) {
		return true;
	}
	_lyrics = lyrics;
	_lines = std::move(lines);
	_linesWidth = 0;
	_current = -1;
	updateCurrentLine();
	update();
	if (!fromCache && lyrics == Lyrics::Synced && !_cacheKey.isEmpty()) {
		const auto cached = QJsonObject{
			{ u"title"_q, _title },
			{ u"performer"_q, _performer },
			{ u"syncedLyrics"_q, synced },
		};
		const auto key = _cacheKey;
		_cache.with([key, cached](const QDir &directory) {
			if (SavePlayerFile(
					directory.filePath(key + u".json"_q),
					QJsonDocument(cached).toJson(QJsonDocument::Compact),
					kLyricsFileLimit)) {
				TrimPlayerCache(directory);
			}
		});
	}
	return true;
}

QRect View::coverRect() const {
	const auto size = S(208);
	return QRect(S(74), S(62), size, size);
}

QRect View::sliderRect() const {
	return QRect(S(24), S(390), S(308), S(6));
}

QRect View::volumeRect() const {
	return QRect(S(60), S(510), S(142), S(6));
}

QRect View::lyricsPanelRect() const {
	const auto left = S(352);
	return QRect(left, S(20), width() - left - S(24), _height - S(40));
}

QRect View::lyricsRect() const {
	const auto panel = lyricsPanelRect();
	return QRect(
		panel.x() + S(12),
		panel.y() + S(52),
		panel.width() - S(28),
		panel.height() - S(64));
}

QRect View::buttonRect(Button button) const {
	const auto deckX = S(24);
	const auto deckW = S(308);
	const auto centerX = deckX + deckW / 2;
	const auto transportY = S(434);
	const auto panel = lyricsPanelRect();
	switch (button) {
	case Button::Title:
	case Button::Artist: {
		const auto title = (button == Button::Title);
		const auto &font = title ? _titleFont : _subtitleFont;
		const auto &text = title ? _title : _performer;
		const auto w = text.trimmed().isEmpty() ? 0 : std::min(deckW, font->width(text));
		return QRect(deckX, title ? S(330) : S(356), w, font->height);
	}
	case Button::Play:
		return QRect(centerX - S(27), transportY, S(54), S(44));
	case Button::Previous:
		return QRect(centerX - S(27) - S(12) - S(44), transportY + S(3), S(44), S(38));
	case Button::Next:
		return QRect(centerX + S(27) + S(12), transportY + S(3), S(44), S(38));
	case Button::Shuffle:
		return QRect(deckX, transportY + S(4), S(36), S(36));
	case Button::Repeat:
		return QRect(deckX + deckW - S(36), transportY + S(4), S(36), S(36));
	case Button::Mute:
		return QRect(deckX, S(498), S(30), S(30));
	case Button::ShowMessage:
		return QRect(deckX + deckW - S(104), S(498), S(104), S(30));
	case Button::CopyLyrics:
		return QRect(panel.right() - S(116), panel.y() + S(8), S(104), S(28));
	default:
		return QRect();
	}
}

void View::layoutLines() {
	const auto rect = lyricsRect();
	if (_linesWidth == rect.width()) {
		return;
	}
	_linesWidth = rect.width();
	const auto textWidth = std::max(S(60), rect.width() - S(24));
	auto top = 0;
	for (auto &line : _lines) {
		const auto text = line.text.isEmpty() ? u"..."_q : line.text;
		line.top = top;
		const auto textHeight = QFontMetrics(_currentFont->f).boundingRect(
			QRect(0, 0, textWidth, 10000),
			Qt::TextWordWrap,
			text).height();
		line.height = textHeight + S(14);
		top += line.height + S(6);
	}
	_linesHeight = top;
}

void View::updateCurrentLine() {
	if (_lyrics != Lyrics::Synced || _lines.empty()) {
		return;
	}
	layoutLines();
	const auto now = position();
	const auto next = std::upper_bound(
		_lines.begin(), _lines.end(), now, [](crl::time time, const Line &line) {
			return time < line.time;
		});
	const auto current = int(next - _lines.begin()) - 1;
	if (current == _current) {
		return;
	}
	_current = current;
	const auto rect = lyricsRect();
	const auto &line = _lines[std::max(current, 0)];
	const auto target = std::clamp(
		float64(line.top + line.height / 2 - rect.height() / 3),
		0.,
		float64(std::max(_linesHeight - rect.height(), 0)));
	_scrollFrom = _scroll;
	_scrollTo = target;
	_scrollAnimation.stop();
	_scrollAnimation.start([=] {
		_scroll = _scrollFrom
			+ (_scrollTo - _scrollFrom) * _scrollAnimation.value(1.);
		update(lyricsPanelRect());
	}, 0., 1., 380, anim::easeOutCirc);
}

Button View::buttonAt(QPoint point, int *line) const {
	for (const auto button : {
			Button::Play,
			Button::Previous,
			Button::Next,
			Button::Shuffle,
			Button::Repeat,
			Button::Mute,
			Button::ShowMessage,
			Button::Title,
			Button::Artist,
			Button::CopyLyrics }) {
		if (buttonRect(button).contains(point)) {
			if (button == Button::CopyLyrics && _lines.empty()) {
				return Button::None;
			}
			return button;
		}
	}
	if (sliderRect().marginsAdded({ S(6), S(12), S(6), S(12) }).contains(point)) {
		return Button::Slider;
	}
	if (volumeRect().marginsAdded({ S(6), S(12), S(6), S(12) }).contains(point)) {
		return Button::Volume;
	}
	const auto rect = lyricsRect();
	if (_lyrics == Lyrics::Synced && rect.contains(point)) {
		const auto y = point.y() - rect.y() + int(_scroll);
		const auto i = FirstLineAt(_lines, y);
		if (i < int(_lines.size()) && y >= _lines[i].top) {
			if (line) {
				*line = i;
			}
			return Button::Line;
		}
	}
	return Button::None;
}

void View::seekTo(float64 progress) {
	const auto instance = Media::Player::instance();
	instance->startSeeking(Type::Song);
	instance->finishSeeking(Type::Song, std::clamp(progress, 0., 1.));
}

void View::mouseMoveEvent(QMouseEvent *e) {
	if (_seeking) {
		const auto rect = sliderRect();
		_seekValue = std::clamp(
			float64(e->pos().x() - rect.x()) / rect.width(),
			0.,
			1.);
		update();
		return;
	}
	if (_volumeDragging) {
		const auto rect = volumeRect();
		applyVolume(float64(e->pos().x() - rect.x()) / rect.width());
		return;
	}
	auto overLine = -1;
	const auto over = buttonAt(e->pos(), &overLine);
	if (_over != over || _overLine != overLine) {
		_over = over;
		_overLine = overLine;
		setCursor((over == Button::None)
			? style::cur_default
			: style::cur_pointer);
		update();
	}
}

void View::leaveEventHook(QEvent *e) {
	if (!_seeking && !_volumeDragging && (_over != Button::None || _overLine != -1)) {
		_over = Button::None;
		_overLine = -1;
		setCursor(style::cur_default);
		update();
	}
}

void View::mousePressEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton) {
		return;
	}
	const auto hit = buttonAt(e->pos());
	_pressed = hit;
	if (hit == Button::Slider && length() > 0) {
		_seeking = true;
		Media::Player::instance()->startSeeking(Type::Song);
		mouseMoveEvent(e);
	} else if (hit == Button::Volume) {
		_volumeDragging = true;
		mouseMoveEvent(e);
	}
}

void View::mouseReleaseEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton) {
		return;
	}
	if (_seeking) {
		_seeking = false;
		Media::Player::instance()->finishSeeking(Type::Song, _seekValue);
		update();
		return;
	}
	if (_volumeDragging) {
		_volumeDragging = false;
		update();
		return;
	}
	auto line = -1;
	const auto hit = buttonAt(e->pos(), &line);
	const auto pressed = std::exchange(_pressed, Button::None);
	if (hit == Button::Artist || hit == Button::Title) {
		if (hit == pressed) {
			const auto url = MusicSearchUrl(_performer, hit == Button::Title ? _title : QString());
			if (!url.isEmpty()) {
				QDesktopServices::openUrl(url);
			}
		}
		return;
	}
	const auto instance = Media::Player::instance();
	switch (hit) {
	case Button::Previous: instance->previous(Type::Song); break;
	case Button::Next: instance->next(Type::Song); break;
	case Button::Play: instance->playPause(Type::Song); break;
	case Button::Shuffle: {
		auto &settings = Core::App().settings();
		settings.setPlayerOrderMode(
			(settings.playerOrderMode() == Media::OrderMode::Shuffle)
				? Media::OrderMode::Default
				: Media::OrderMode::Shuffle);
		Core::App().saveSettingsDelayed();
		update();
	} break;
	case Button::Repeat: {
		auto &settings = Core::App().settings();
		const auto mode = settings.playerRepeatMode();
		settings.setPlayerRepeatMode((mode == Media::RepeatMode::None)
			? Media::RepeatMode::All
			: (mode == Media::RepeatMode::All)
			? Media::RepeatMode::One
			: Media::RepeatMode::None);
		Core::App().saveSettingsDelayed();
		update();
	} break;
	case Button::Mute: {
		const auto &settings = Core::App().settings();
		const auto next = (settings.songVolume() > 0.)
			? 0.
			: (settings.rememberedSongVolume() > 0.
				? settings.rememberedSongVolume()
				: 1.);
		applyVolume(next);
	} break;
	case Button::ShowMessage:
		if (_controller->session().data().message(_context)) {
			const auto controller = _controller;
			const auto context = _context;
			auto box = QPointer<Ui::BoxContent>();
			for (auto w = parentWidget(); w; w = w->parentWidget()) {
				if (const auto candidate = dynamic_cast<Ui::BoxContent*>(w)) {
					box = candidate;
					break;
				}
			}
			if (box) {
				box->closeBox();
			}
			crl::on_main(controller, [controller, context] {
				if (const auto item = controller->session().data().message(context)) {
					controller->showMessage(item);
				}
			});
		}
		break;
	case Button::CopyLyrics:
		if (!_lines.empty()) {
			auto text = QStringList();
			for (const auto &entry : _lines) {
				text.push_back(entry.text);
			}
			QGuiApplication::clipboard()->setText(text.join('\n'));
			_controller->showToast(QString::fromUtf8("Текст песни скопирован"));
		}
		break;
	case Button::Line:
		if (line >= 0 && length() > 0) {
			seekTo(float64(_lines[line].time) / length());
		}
		break;
	default: break;
	}
}

void View::contextMenuEvent(QContextMenuEvent *e) {
	if (!_cacheKey.isEmpty() && coverRect().contains(e->pos())) {
		showCoverMenu(e->globalPos());
		e->accept();
		return;
	}
	RpWidget::contextMenuEvent(e);
}

void View::wheelEvent(QWheelEvent *e) {
	const auto hit = buttonAt(e->position().toPoint());
	if (hit == Button::Volume || hit == Button::Mute) {
		const auto delta = (e->angleDelta().y() > 0) ? 0.05 : -0.05;
		applyVolume(Core::App().settings().songVolume() + delta);
		return;
	}
	if (_lyrics != Lyrics::Plain && _lyrics != Lyrics::Synced) {
		return;
	}
	layoutLines();
	const auto rect = lyricsRect();
	_scrollAnimation.stop();
	_scroll = std::clamp(
		_scroll - e->angleDelta().y() / 2.,
		0.,
		float64(std::max(_linesHeight - rect.height(), 0)));
	update(lyricsPanelRect());
}

void View::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);

	const auto progress = _colors.value(1.);
	const auto accent = Mix(_wasAccent, _accent, progress);
	const auto radius = TriangleGramUiSettings::modernBoxRadius(st::boxRadius);
	auto clip = QPainterPath();
	clip.addRoundedRect(QRectF(rect()), radius, radius);
	p.setClipPath(clip);

	const auto themeBg = st::boxBg->c;
	const auto baseDark = (themeBg.lightness() < 64)
		? Mix(QColor(13, 15, 20), themeBg, 0.35)
		: QColor(14, 16, 22);
	const auto baseBottom = QColor(
		std::max(0, baseDark.red() - 4),
		std::max(0, baseDark.green() - 4),
		std::max(0, baseDark.blue() - 3));
	auto bgGrad = QLinearGradient(0, 0, width(), height());
	bgGrad.setColorAt(0., baseDark);
	bgGrad.setColorAt(1., baseBottom);
	p.fillRect(rect(), bgGrad);

	const auto cover = coverRect();
	auto glow = QRadialGradient(
		QPointF(cover.center().x(), cover.center().y() - S(20)),
		S(270));
	auto glowInner = accent;
	glowInner.setAlpha(46);
	auto glowMid = accent;
	glowMid.setAlpha(14);
	auto glowOuter = accent;
	glowOuter.setAlpha(0);
	glow.setColorAt(0., glowInner);
	glow.setColorAt(0.55, glowMid);
	glow.setColorAt(1., glowOuter);
	p.fillRect(rect(), glow);

	auto topEdge = QLinearGradient(0, 0, width(), 0);
	auto accentEdge = accent;
	accentEdge.setAlpha(160);
	topEdge.setColorAt(0., accentEdge);
	topEdge.setColorAt(0.45, QColor(accent.red(), accent.green(), accent.blue(), 45));
	topEdge.setColorAt(1., QColor(255, 255, 255, 18));
	p.fillRect(QRect(0, 0, width(), S(2)), topEdge);

	const auto panel = lyricsPanelRect();
	if (e->region().intersects(QRect(0, 0, panel.x(), height()))) {
		paintCover(p, accent);
		paintControls(p, accent);
	}
	if (e->region().intersects(panel)) {
		paintLyrics(p, accent);
	}

	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QColor(255, 255, 255, 24), 1.));
	p.drawRoundedRect(
		QRectF(rect()).adjusted(.5, .5, -.5, -.5),
		std::max(0.5, radius - .5),
		std::max(0.5, radius - .5));
}

void View::paintCover(QPainter &p, const QColor &accent) {
	const auto playing = Media::Player::ShowPauseIcon(_state.state);
	const auto cover = coverRect();
	const auto cx = cover.x() + cover.width() * 0.5;
	const auto cy = cover.y() + cover.height() * 0.5;
	const auto baseR = cover.width() * 0.5;
	const auto beatExpand = playing ? (double(_eqBeat) * S(3)) : 0.;
	const auto coverR = baseR + beatExpand;
	const auto wavePulse = playing ? (double(_eqBeat) * S(14)) : 0.;
	const auto maxWaveR = baseR + S(52);
	constexpr auto kWavePoints = 48;
	constexpr auto kFullTurn = 6.283185307179586;
	static const auto directions = [] {
		auto result = std::array<QPointF, kWavePoints>();
		for (auto i = 0; i != kWavePoints; ++i) {
			const auto a = double(i) / kWavePoints * kFullTurn;
			result[i] = QPointF(std::cos(a), std::sin(a));
		}
		return result;
	}();

	auto h = 0, s = 0, v = 0;
	accent.getHsv(&h, &s, &v);
	const auto safeHue = (h < 0) ? 210 : h;
	const auto accentAlt = QColor::fromHsv(
		(safeHue + 28) % 360,
		std::min(255, std::max(s, 90) + 18),
		std::min(255, v + 18));
	const auto accentWarm = QColor::fromHsv(
		(safeHue + 334) % 360,
		std::min(255, std::max(s, 90) + 12),
		std::min(255, v + 14));

	const auto sampleBand = [&](double normAngle) -> double {
		const auto t = std::fmod(normAngle + 10., 1.);
		const auto mirror = (t <= 0.5) ? (t * 2.) : ((1. - t) * 2.);
		const auto fidx = mirror * double(kEqBars - 1);
		const auto i0 = std::clamp(int(std::floor(fidx)), 0, kEqBars - 1);
		const auto i1 = std::min(kEqBars - 1, i0 + 1);
		const auto frac = fidx - double(i0);
		return double(_eqBars[i0]) * (1. - frac) + double(_eqBars[i1]) * frac;
	};

	const auto buildWavePath = [&](
			double extraBase,
			double specAmp,
			double harmA,
			int freqA,
			double phaseA,
			double harmB,
			int freqB,
			double phaseB) {
		auto pts = std::array<QPointF, kWavePoints>();
		for (auto i = 0; i < kWavePoints; ++i) {
			const auto norm = double(i) / kWavePoints;
			const auto a = norm * kFullTurn;
			const auto level = playing ? std::clamp(sampleBand(norm), 0.12, 1.) : 0.14;
			const auto wave = playing
				? (harmA * std::sin(double(freqA) * a + phaseA)
					+ harmB * std::cos(double(freqB) * a + phaseB))
				: (harmA * 0.25 * std::sin(double(freqA) * a + phaseA));
			const auto rr = std::min(
				coverR + extraBase + specAmp * level + wave + wavePulse,
				maxWaveR);
			pts[i] = QPointF(cx, cy) + directions[i] * rr;
		}
		auto path = QPainterPath();
		const auto firstMid = (pts.back() + pts.front()) * 0.5;
		path.moveTo(firstMid);
		for (auto i = 0; i < kWavePoints; ++i) {
			const auto &cur = pts[i];
			const auto &nxt = pts[(i + 1) % kWavePoints];
			path.quadTo(cur, (cur + nxt) * 0.5);
		}
		path.closeSubpath();
		return path;
	};

	const auto auraR = coverR + S(50) + beatExpand * 2.5;
	auto aura = QRadialGradient(QPointF(cx, cy), auraR);
	auto auraCore = accent;
	auraCore.setAlpha(playing ? (78 + int(std::round(_eqBeat * 52.f))) : 28);
	auto auraMid = accentAlt;
	auraMid.setAlpha(playing ? (34 + int(std::round(_eqBeat * 24.f))) : 10);
	auto auraEdge = accent;
	auraEdge.setAlpha(0);
	aura.setColorAt(0.55, auraCore);
	aura.setColorAt(0.80, auraMid);
	aura.setColorAt(1.00, auraEdge);
	p.setPen(Qt::NoPen);
	p.setBrush(aura);
	p.drawEllipse(QPointF(cx, cy), auraR, auraR);

	const auto outerWave = buildWavePath(
		S(7),
		playing ? S(26) : S(3),
		S(6.5),
		3,
		double(_eqWavePhase),
		S(4.5),
		5,
		-double(_eqWavePhase) * 1.35);
	auto outerGrad = QLinearGradient(cx - auraR * 0.7, cy - auraR * 0.7, cx + auraR * 0.7, cy + auraR * 0.7);
	auto oc1 = accentAlt;
	auto oc2 = accent;
	oc1.setAlpha(playing ? (66 + int(std::round(_eqBeat * 40.f))) : 26);
	oc2.setAlpha(playing ? (48 + int(std::round(_eqBeat * 34.f))) : 18);
	outerGrad.setColorAt(0., oc1);
	outerGrad.setColorAt(1., oc2);
	p.setPen(Qt::NoPen);
	p.setBrush(outerGrad);
	p.drawPath(outerWave);

	const auto innerWave = buildWavePath(
		S(4),
		playing ? S(21) : S(2),
		S(5.2),
		4,
		-double(_eqWavePhase) * 1.25,
		S(3.5),
		6,
		double(_eqWavePhase) * 1.65);
	auto innerGrad = QLinearGradient(cx + auraR * 0.6, cy - auraR * 0.6, cx - auraR * 0.6, cy + auraR * 0.6);
	auto ic1 = accentWarm;
	auto ic2 = accent;
	auto ic3 = accentAlt;
	ic1.setAlpha(playing ? (96 + int(std::round(_eqBeat * 48.f))) : 36);
	ic2.setAlpha(playing ? (82 + int(std::round(_eqBeat * 42.f))) : 28);
	ic3.setAlpha(playing ? (92 + int(std::round(_eqBeat * 46.f))) : 32);
	innerGrad.setColorAt(0.0, ic1);
	innerGrad.setColorAt(0.5, ic2);
	innerGrad.setColorAt(1.0, ic3);
	auto waveRim = accent.lighter(135);
	waveRim.setAlpha(playing ? (135 + int(std::round(_eqBeat * 55.f))) : 45);
	p.setBrush(innerGrad);
	p.setPen(QPen(waveRim, 1.1));
	p.drawPath(innerWave);

	const auto circleRect = QRectF(cx - coverR, cy - coverR, coverR * 2., coverR * 2.);

	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 125));
	p.drawEllipse(circleRect.adjusted(-S(2), S(4), S(2), S(8)));

	const auto center = QPointF(cx, cy);
	const auto labelR = coverR * (_cover.isNull() ? 0.46 : 0.72);
	auto vinyl = QRadialGradient(center, coverR);
	vinyl.setColorAt(0., QColor(8, 9, 14));
	vinyl.setColorAt(0.82, QColor(22, 23, 31));
	vinyl.setColorAt(0.98, QColor(10, 11, 16));
	vinyl.setColorAt(1., QColor(35, 36, 44));
	p.setBrush(vinyl);
	p.drawEllipse(circleRect);
	p.setBrush(Qt::NoBrush);
	for (auto i = 0; ; ++i) {
		const auto r = coverR * (0.955 - i * 0.023);
		if (r < labelR + coverR * 0.036) {
			break;
		}
		p.setPen(QPen(QColor(192, 202, 228, (i % 5 == 0) ? 42 : 19), coverR * 0.007));
		p.drawEllipse(center, r, r);
	}

	auto sheen = QConicalGradient(center, 14.);
	for (const auto offset : { 0., 0.5 }) {
		sheen.setColorAt(offset, QColor(165, 189, 235, 0));
		sheen.setColorAt(offset + 0.07, QColor(165, 189, 235, 13));
		sheen.setColorAt(offset + 0.10, QColor(223, 231, 248, 58));
		sheen.setColorAt(offset + 0.16, QColor(193, 214, 248, 15));
		sheen.setColorAt(offset + 0.24, QColor(165, 189, 235, 0));
		sheen.setColorAt(offset + 0.39, QColor(167, 183, 212, 19));
	}
	sheen.setColorAt(1., QColor(165, 189, 235, 0));
	p.setPen(Qt::NoPen);
	p.setBrush(sheen);
	p.drawEllipse(circleRect);

	p.save();
	p.translate(center);
	p.rotate(_discAngle);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	const auto label = QRectF(-labelR, -labelR, 2. * labelR, 2. * labelR);
	auto path = QPainterPath();
	path.addEllipse(label);
	p.setClipPath(path, Qt::IntersectClip);
	if (!_cover.isNull()) {
		const auto side = std::min(_cover.width(), _cover.height());
		p.drawImage(label, _cover, QRectF(
			(_cover.width() - side) / 2.,
			(_cover.height() - side) / 2.,
			side,
			side));
	} else {
		auto ink = QLinearGradient(label.topLeft(), label.bottomRight());
		ink.setColorAt(0., accentAlt.lighter(145));
		ink.setColorAt(0.52, accent);
		ink.setColorAt(1., accentWarm.darker(165));
		p.fillRect(label, ink);
		p.scale(labelR, labelR);
		auto wave = QPainterPath();
		wave.moveTo(-1., 0.);
		wave.cubicTo(-0.2, -1.35, 0.25, 0.36, 1., -0.65);
		wave.lineTo(1., 1.);
		wave.lineTo(-1., 1.);
		p.fillPath(wave, QColor(10, 16, 37, 85));
		p.setBrush(QColor(255, 255, 255, 218));
		p.drawEllipse(QPointF(-0.33, -0.57), 0.105, 0.105);
	}
	p.restore();

	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QColor(255, 255, 255, 58), coverR * 0.009));
	p.drawEllipse(center, labelR, labelR);
	p.setPen(QPen(QColor(0, 0, 0, 158), coverR * 0.024));
	p.drawEllipse(center, labelR + coverR * 0.017, labelR + coverR * 0.017);
	p.setPen(QPen(QColor(215, 224, 240, 150), coverR * 0.012));
	p.setBrush(QColor(10, 11, 16));
	p.drawEllipse(center, coverR * 0.048, coverR * 0.048);

	auto rimGrad = QLinearGradient(circleRect.topLeft(), circleRect.bottomRight());
	if (playing) {
		auto r1 = accent.lighter(145);
		r1.setAlpha(185);
		auto r2 = QColor(255, 255, 255, 65);
		auto r3 = accentAlt;
		r3.setAlpha(155);
		rimGrad.setColorAt(0.0, r1);
		rimGrad.setColorAt(0.5, r2);
		rimGrad.setColorAt(1.0, r3);
	} else {
		rimGrad.setColorAt(0.0, QColor(255, 255, 255, 95));
		rimGrad.setColorAt(0.5, QColor(255, 255, 255, 26));
		rimGrad.setColorAt(1.0, QColor(255, 255, 255, 68));
	}
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(rimGrad, 1.3));
	p.drawEllipse(circleRect.adjusted(0.65, 0.65, -0.65, -0.65));
}

void View::paintControls(QPainter &p, const QColor &accent) {
	const auto deckX = S(24);
	const auto deckW = S(308);
	p.setPen((_over == Button::Title) ? accent.lighter(145) : QColor(248, 250, 252));
	p.setFont(_titleFont->f);
	p.drawText(
		QRect(deckX, S(330), deckW, _titleFont->height),
		Qt::AlignLeft | Qt::AlignVCenter,
		_titleFont->elided(_title, deckW));
	p.setPen((_over == Button::Artist) ? accent.lighter(145) : QColor(168, 176, 198));
	p.setFont(_subtitleFont->f);
	p.drawText(
		QRect(deckX, S(356), deckW, _subtitleFont->height),
		Qt::AlignLeft | Qt::AlignVCenter,
		_subtitleFont->elided(_performer, deckW));

	const auto slider = sliderRect();
	const auto total = length();
	const auto now = position();
	const auto value = (total > 0)
		? std::clamp(float64(now) / total, 0., 1.)
		: 0.;
	const auto sliderRadius = slider.height() / 2.;
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(255, 255, 255, 30));
	p.drawRoundedRect(QRectF(slider), sliderRadius, sliderRadius);

	const auto filled = std::max(0, int(std::round(slider.width() * value)));
	if (filled > 0) {
		auto fillGrad = QLinearGradient(slider.left(), 0, slider.right(), 0);
		fillGrad.setColorAt(0., accent);
		fillGrad.setColorAt(1., accent.lighter(128));
		p.setBrush(fillGrad);
		p.drawRoundedRect(
			QRectF(slider.x(), slider.y(), filled, slider.height()),
			sliderRadius,
			sliderRadius);
	}
	if (_over == Button::Slider || _seeking) {
		const auto thumbX = slider.x() + filled;
		const auto thumbRect = QRectF(
			thumbX - S(3),
			slider.center().y() - S(7),
			S(6),
			S(14));
		p.setBrush(QColor(accent.red(), accent.green(), accent.blue(), 75));
		p.drawRoundedRect(thumbRect.adjusted(-2., -2., 2., 2.), S(4), S(4));
		p.setBrush(Qt::white);
		p.drawRoundedRect(thumbRect, S(3), S(3));
	}

	p.setFont(_timeFont->f);
	const auto timesTop = slider.bottom() + S(7);
	p.setPen(QColor(226, 232, 240));
	p.drawText(
		QRect(slider.x(), timesTop, slider.width() / 2, _timeFont->height),
		Qt::AlignLeft,
		FormatTime(now));
	p.setPen(QColor(148, 156, 178));
	p.drawText(
		QRect(slider.x() + slider.width() / 2, timesTop, slider.width() / 2, _timeFont->height),
		Qt::AlignRight,
		FormatTime(total));

	const auto paintDeckButton = [&](QRect r, bool active, bool over, int rad) {
		p.setBrush(active
			? QColor(accent.red(), accent.green(), accent.blue(), over ? 58 : 40)
			: QColor(255, 255, 255, over ? 30 : 14));
		p.setPen(QPen(
			active
				? QColor(accent.red(), accent.green(), accent.blue(), 150)
				: QColor(255, 255, 255, over ? 48 : 22),
			1.));
		p.drawRoundedRect(QRectF(r).adjusted(.5, .5, -.5, -.5), rad, rad);
	};

	const auto paintSkip = [&](Button btn, bool forward) {
		const auto r = buttonRect(btn);
		const auto over = (_over == btn);
		paintDeckButton(r, false, over, S(8));
		const auto center = r.center();
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(245, 248, 255, over ? 255 : 215));
		const auto h = S(7);
		const auto w = S(8);
		const auto dir = forward ? 1 : -1;
		for (auto i = 0; i != 2; ++i) {
			const auto start = center.x() - dir * w + dir * i * w;
			auto tri = QPolygonF();
			tri << QPointF(start, center.y() - h)
				<< QPointF(start + dir * w, center.y())
				<< QPointF(start, center.y() + h);
			p.drawPolygon(tri);
		}
		const auto barX = forward
			? (center.x() + w)
			: (center.x() - w - S(2));
		p.drawRoundedRect(QRectF(barX, center.y() - h, S(2.5), 2 * h), 1., 1.);
	};
	paintSkip(Button::Previous, false);
	paintSkip(Button::Next, true);

	const auto playRect = buttonRect(Button::Play);
	const auto playOver = (_over == Button::Play);
	const auto playFill = playOver ? accent.lighter(112) : accent;
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(accent.red(), accent.green(), accent.blue(), playOver ? 64 : 38));
	p.drawRoundedRect(QRectF(playRect).adjusted(-2., -2., 2., 2.), S(12), S(12));
	p.setBrush(playFill);
	p.drawRoundedRect(QRectF(playRect), S(10), S(10));
	const auto playFg = (playFill.lightness() > 155) ? QColor(12, 14, 18) : QColor(255, 255, 255);
	p.setBrush(playFg);
	const auto play = playRect.center();
	if (Media::Player::ShowPauseIcon(_state.state)) {
		const auto h = S(9);
		p.drawRoundedRect(QRectF(play.x() - S(7), play.y() - h, S(5), 2 * h), S(1.5), S(1.5));
		p.drawRoundedRect(QRectF(play.x() + S(2), play.y() - h, S(5), 2 * h), S(1.5), S(1.5));
	} else {
		const auto h = S(10);
		auto tri = QPolygonF();
		tri << QPointF(play.x() - S(6), play.y() - h)
			<< QPointF(play.x() + S(10), play.y())
			<< QPointF(play.x() - S(6), play.y() + h);
		p.drawPolygon(tri);
	}

	const auto &settings = Core::App().settings();
	const auto shuffle = (settings.playerOrderMode() == Media::OrderMode::Shuffle);
	const auto repeat = settings.playerRepeatMode();
	const auto paintToggle = [&](Button btn, const style::icon &icon, bool active) {
		const auto r = buttonRect(btn);
		const auto over = (_over == btn);
		paintDeckButton(r, active, over, S(8));
		icon.paintInCenter(
			p,
			r,
			active ? accent.lighter(125) : QColor(235, 240, 255, over ? 245 : 175));
	};
	paintToggle(Button::Shuffle, st::mediaPlayerShuffleIcon, shuffle);
	paintToggle(
		Button::Repeat,
		(repeat == Media::RepeatMode::One)
			? st::mediaPlayerRepeatOneIcon
			: st::mediaPlayerRepeatButton.icon,
		repeat != Media::RepeatMode::None);

	const auto vol = std::clamp(settings.songVolume(), 0., 1.);
	const auto muteRect = buttonRect(Button::Mute);
	paintDeckButton(muteRect, false, _over == Button::Mute, S(7));
	const auto &volIcon = (vol <= 0.001)
		? st::mediaPlayerVolumeIcon0
		: (vol < 0.66)
		? st::mediaPlayerVolumeIcon1
		: st::mediaPlayerVolumeToggle.icon;
	volIcon.paintInCenter(
		p,
		muteRect,
		(vol <= 0.001)
			? QColor(255, 110, 130, 220)
			: QColor(235, 240, 255, (_over == Button::Mute) ? 255 : 185));

	const auto volBar = volumeRect();
	const auto volR = volBar.height() / 2.;
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(255, 255, 255, 28));
	p.drawRoundedRect(QRectF(volBar), volR, volR);
	const auto volW = int(std::round(volBar.width() * vol));
	if (volW > 0) {
		p.setBrush(accent);
		p.drawRoundedRect(QRectF(volBar.x(), volBar.y(), volW, volBar.height()), volR, volR);
	}
	if (_over == Button::Volume || _volumeDragging) {
		p.setBrush(Qt::white);
		p.drawRoundedRect(
			QRectF(volBar.x() + volW - S(2), volBar.center().y() - S(5), S(4), S(10)),
			S(2),
			S(2));
	}

	const auto msgRect = buttonRect(Button::ShowMessage);
	const auto msgOver = (_over == Button::ShowMessage);
	paintDeckButton(msgRect, false, msgOver, S(7));
	const auto msgIconRect = QRect(msgRect.x() + S(8), msgRect.y(), S(20), msgRect.height());
	st::menuIconShowInChat.paintInCenter(
		p,
		msgIconRect,
		QColor(235, 240, 255, msgOver ? 255 : 195));
	p.setFont(_timeFont->f);
	p.setPen(QColor(235, 240, 255, msgOver ? 255 : 195));
	p.drawText(
		QRect(msgRect.x() + S(32), msgRect.y(), msgRect.width() - S(38), msgRect.height()),
		Qt::AlignLeft | Qt::AlignVCenter,
		QString::fromUtf8("В чат"));
}

void View::paintLyrics(QPainter &p, const QColor &accent) {
	const auto panel = lyricsPanelRect();
	const auto panelR = S(10);
	p.setPen(QPen(QColor(255, 255, 255, 22), 1.));
	p.setBrush(QColor(255, 255, 255, 9));
	p.drawRoundedRect(QRectF(panel).adjusted(.5, .5, -.5, -.5), panelR, panelR);

	const auto headerH = S(44);
	p.fillRect(
		QRect(panel.x() + 1, panel.y() + headerH, panel.width() - 2, 1),
		QColor(255, 255, 255, 18));

	p.setFont(_badgeFont->f);
	p.setPen(QColor(180, 188, 208));
	const auto hdrLabel = QString::fromUtf8("ТЕКСТ ПЕСНИ");
	const auto hdrLabelW = _badgeFont->width(hdrLabel);
	p.drawText(
		QRect(panel.x() + S(16), panel.y(), hdrLabelW + S(4), headerH),
		Qt::AlignLeft | Qt::AlignVCenter,
		hdrLabel);

	const auto synced = (_lyrics == Lyrics::Synced);
	const auto statusText = synced
		? u"SYNC"_q
		: (_lyrics == Lyrics::Plain)
		? u"TEXT"_q
		: (_lyrics == Lyrics::Loading)
		? QString::fromUtf8("ПОИСК")
		: QString();
	if (!statusText.isEmpty()) {
		const auto pillW = _badgeFont->width(statusText) + S(16);
		const auto pillRect = QRect(
			panel.x() + S(26) + hdrLabelW,
			panel.y() + (headerH - S(20)) / 2,
			pillW,
			S(20));
		p.setPen(QPen(
			synced
				? QColor(accent.red(), accent.green(), accent.blue(), 130)
				: QColor(255, 255, 255, 28),
			1.));
		p.setBrush(synced
			? QColor(accent.red(), accent.green(), accent.blue(), 36)
			: QColor(255, 255, 255, 14));
		p.drawRoundedRect(QRectF(pillRect).adjusted(.5, .5, -.5, -.5), S(5), S(5));
		p.setPen(synced ? accent.lighter(130) : QColor(190, 198, 218));
		p.drawText(pillRect, Qt::AlignCenter, statusText);
	}

	const auto copyRect = buttonRect(Button::CopyLyrics);
	const auto canCopy = !_lines.empty();
	const auto copyOver = canCopy && (_over == Button::CopyLyrics);
	p.setPen(QPen(QColor(255, 255, 255, copyOver ? 48 : (canCopy ? 22 : 12)), 1.));
	p.setBrush(QColor(255, 255, 255, copyOver ? 28 : (canCopy ? 12 : 6)));
	p.drawRoundedRect(QRectF(copyRect).adjusted(.5, .5, -.5, -.5), S(6), S(6));
	const auto copyAlpha = !canCopy ? 80 : (copyOver ? 255 : 200);
	st::menuIconCopy.paintInCenter(
		p,
		QRect(copyRect.x() + S(6), copyRect.y(), S(20), copyRect.height()),
		QColor(235, 240, 255, copyAlpha));
	p.setFont(_timeFont->f);
	p.setPen(QColor(235, 240, 255, copyAlpha));
	p.drawText(
		QRect(copyRect.x() + S(28), copyRect.y(), copyRect.width() - S(32), copyRect.height()),
		Qt::AlignLeft | Qt::AlignVCenter,
		QString::fromUtf8("Копировать"));

	const auto rect = lyricsRect();
	if (_lyrics == Lyrics::Loading || _lyrics == Lyrics::None) {
		p.setPen(QColor(156, 166, 190));
		p.setFont(_subtitleFont->f);
		p.drawText(
			rect,
			Qt::AlignCenter | Qt::TextWordWrap,
			(_lyrics == Lyrics::Loading)
				? QString::fromUtf8("Поиск текста песни...")
				: QString::fromUtf8("Текст песни не найден"));
		return;
	}
	layoutLines();
	p.save();
	p.setClipRect(rect, Qt::IntersectClip);
	for (auto i = FirstLineAt(_lines, int(_scroll)); i < int(_lines.size()); ++i) {
		const auto &line = _lines[i];
		const auto top = rect.y() + line.top - int(_scroll);
		if (top > rect.bottom()) {
			break;
		}
		const auto current = synced && (i == _current);
		const auto passed = synced && (i < _current);
		const auto hovered = synced && (_over == Button::Line) && (_overLine == i);
		const auto rowRect = QRect(rect.x(), top, rect.width(), line.height);

		if (current) {
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(accent.red(), accent.green(), accent.blue(), 42));
			p.drawRoundedRect(QRectF(rowRect), S(7), S(7));
		} else if (hovered) {
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(255, 255, 255, 16));
			p.drawRoundedRect(QRectF(rowRect), S(7), S(7));
		}

		const auto edge = std::min(
			top + line.height - rect.y(),
			rect.bottom() - top);
		const auto edgeFade = std::clamp(edge / float64(S(32)), 0., 1.);
		const auto alpha = current
			? 255
			: hovered
			? 235
			: !synced
			? 215
			: passed
			? 105
			: 175;
		p.setPen(QColor(244, 247, 255, int(alpha * edgeFade)));
		p.setFont((current ? _currentFont : _lineFont)->f);
		p.drawText(
			QRect(rowRect.x() + S(14), rowRect.y() + S(7), rowRect.width() - S(24), rowRect.height() - S(14)),
			Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
			line.text.isEmpty() ? u"..."_q : line.text);
	}
	p.restore();

	if (_linesHeight > rect.height()) {
		const auto maxScroll = float64(_linesHeight - rect.height());
		const auto ratio = std::clamp(rect.height() / float64(_linesHeight), 0.1, 1.);
		const auto thumbH = std::max(S(24), int(rect.height() * ratio));
		const auto thumbY = rect.y()
			+ int((rect.height() - thumbH) * std::clamp(_scroll / maxScroll, 0., 1.));
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(255, 255, 255, 48));
		p.drawRoundedRect(
			QRectF(panel.right() - S(8), thumbY, S(3), thumbH),
			S(1.5),
			S(1.5));
	}
}

class PlayerBox final : public Ui::BoxContent {
public:
	PlayerBox(QWidget*, not_null<Window::SessionController*> controller)
	: _controller(controller) {
	}

protected:
	void prepare() override {
		const auto width = S(820);
		const auto view = Ui::CreateChild<View>(this, _controller);
		view->resizeToWidth(width);
		view->moveToLeft(0, 0);
		view->show();
		setStyle(st::trianglePlayerBox);
		setNoContentMargin(true);
		setDimensions(width, view->height());
	}

private:
	const not_null<Window::SessionController*> _controller;

};

}

void Show(not_null<Window::SessionController*> controller) {
	controller->show(Box<PlayerBox>(controller));
}

}
