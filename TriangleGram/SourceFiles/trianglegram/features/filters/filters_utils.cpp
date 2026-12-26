// Copyright @Radolyn, 2026
#include "trianglegram/features/filters/filters_utils.h"

#include "apiwrap.h"
#include "lang_auto.h"
#include "trianglegram/trianglegram_settings.h"
#include "trianglegram/data/trianglegram_database.h"
#include "trianglegram/features/filters/filters_cache_controller.h"
#include "trianglegram/utils/telegram_helpers.h"
#include "base/qthelp_url.h"
#include "boxes/abstract_box.h"
#include "core/local_url_handlers.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_document.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_text_entity.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "ui/boxes/confirm_box.h"
#include "ui/toast/toast.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <QByteArray>
#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <qjsondocument.h>
#include <QString>
#include <thread>
#include <vector>
#include <QtNetwork/QHttpPart>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

constexpr auto BACKUP_VERSION = 2;

enum class PeerResolveHintType {
	Username,
	Invite,
};

struct PeerResolveHint {
	PeerResolveHintType type = PeerResolveHintType::Username;
	QString value;
};

bool HasChanges(const ApplyChanges &changes) {
	return !changes.newFilters.empty()
		|| !changes.removeFiltersById.empty()
		|| !changes.filtersOverrides.empty()
		|| !changes.newExclusions.empty()
		|| !changes.removeExclusions.empty()
		|| !changes.peersToBeResolved.empty();
}

void AppendChangeSummary(
		TextWithEntities &summary,
		TextWithEntities &&line) {
	if (!summary.text.isEmpty()) {
		summary.append('\n');
	}
	summary.append(std::move(line));
}

TextWithEntities ChangeSummaryText(const ApplyChanges &changes) {
	auto result = tr::marked();

	if (!changes.newFilters.empty()) {
		AppendChangeSummary(
			result,
			tr::tri_FiltersSheetNewFilters(
				tr::now,
				lt_count,
				int(changes.newFilters.size()),
				tr::rich));
	}
	if (!changes.removeFiltersById.empty()) {
		AppendChangeSummary(
			result,
			tr::tri_FiltersSheetRemovedFilters(
				tr::now,
				lt_count,
				int(changes.removeFiltersById.size()),
				tr::rich));
	}
	if (!changes.filtersOverrides.empty()) {
		AppendChangeSummary(
			result,
			tr::tri_FiltersSheetUpdatedFilters(
				tr::now,
				lt_count,
				int(changes.filtersOverrides.size()),
				tr::rich));
	}
	if (!changes.newExclusions.empty()) {
		AppendChangeSummary(
			result,
			tr::tri_FiltersSheetNewExclusions(
				tr::now,
				lt_count,
				int(changes.newExclusions.size()),
				tr::rich));
	}
	if (!changes.removeExclusions.empty()) {
		AppendChangeSummary(
			result,
			tr::tri_FiltersSheetRemovedExclusions(
				tr::now,
				lt_count,
				int(changes.removeExclusions.size()),
				tr::rich));
	}
	if (!changes.peersToBeResolved.empty()) {
		AppendChangeSummary(
			result,
			tr::tri_FiltersSheetDialogsToResolve(
				tr::now,
				lt_count,
				int(changes.peersToBeResolved.size()),
				tr::rich));
	}

	return result;
}

std::optional<PeerResolveHint> ParsePeerResolveHint(QString value) {
	value = value.trimmed();
	if (value.isEmpty()) {
		return std::nullopt;
	}

	const auto converted = Core::TryConvertUrlToLocal(value);
	const auto local = converted.isEmpty() ? value : converted;
	const auto delimiter = local.indexOf('?');
	const auto params = (delimiter > 0)
		? qthelp::url_parse_params(
			local.mid(delimiter + 1),
			qthelp::UrlParamNameTransform::ToLower)
		: QMap<QString, QString>();

	if (local.startsWith(u"tg://join"_q, Qt::CaseInsensitive)) {
		const auto invite = params.value(u"invite"_q);
		if (!invite.isEmpty()) {
			return PeerResolveHint{
				.type = PeerResolveHintType::Invite,
				.value = invite,
			};
		}
	} else if (local.startsWith(u"tg://resolve"_q, Qt::CaseInsensitive)) {
		const auto domain = params.value(u"domain"_q);
		if (!domain.isEmpty()) {
			return PeerResolveHint{
				.type = PeerResolveHintType::Username,
				.value = domain,
			};
		}
	}

	if (value.startsWith('@')) {
		value = value.mid(1);
	}
	if (value.startsWith('+')) {
		return PeerResolveHint{
			.type = PeerResolveHintType::Invite,
			.value = value.mid(1),
		};
	}
	if (value.startsWith("joinchat/"_q, Qt::CaseInsensitive)) {
		return PeerResolveHint{
			.type = PeerResolveHintType::Invite,
			.value = value.mid(9),
		};
	}

	const auto slash = value.indexOf('/');
	if (slash >= 0) {
		value = value.left(slash);
	}
	if (value.isEmpty()) {
		return std::nullopt;
	}
	return PeerResolveHint{
		.type = PeerResolveHintType::Username,
		.value = value,
	};
}

std::vector<char> ParseFilterId(QString id) {
	id.remove('-');
	if (id.size() != 32) {
		return {};
	}

	const auto bytes = QByteArray::fromHex(id.toUtf8());
	if (bytes.size() != 16) {
		return {};
	}
	return std::vector(bytes.constData(), bytes.constData() + bytes.size());
}

PeerData *LoadedPeerFromDialogId(not_null<Data::Session*> data, ID dialogId) {
	if (!dialogId) {
		return nullptr;
	}
	const auto bare = (dialogId < 0) ? -dialogId : dialogId;
	if (dialogId > 0) {
		return data->userLoaded(UserId(bare));
	}
	if (const auto channel = data->channelLoaded(ChannelId(bare))) {
		return channel;
	}
	return data->chatLoaded(ChatId(bare));
}

void ResolveFilterBackupPeers(const std::vector<QString> &peerHints) {
	const auto session = currentSession();
	const auto weakSession = base::make_weak(session);
	const auto cancelled = std::make_shared<std::atomic_bool>(false);
	session->lifetime().add([cancelled] { cancelled->store(true); });
	auto hintsCopy = peerHints;

	crl::async([hintsCopy = std::move(hintsCopy), weakSession, cancelled]
	{
		for (const auto &entry : hintsCopy) {
			if (cancelled->load()) return;
			const auto hint = ParsePeerResolveHint(entry);
			if (!hint || hint->value.isEmpty()) {
				continue;
			}
			auto latch = std::make_shared<TimedCountDownLatch>(1);
			auto floodWait = std::make_shared<std::atomic_bool>(false);

			auto onFail = [=](const MTP::Error &error)
			{
				if (MTP::IsFloodError(error.type())) {
					floodWait->store(true);
				}
				latch->countDown();
			};

			crl::on_main([=]
			{
				const auto session = weakSession.get();
				if (!session || cancelled->load()) { latch->countDown(); return; }
				if (hint->type == PeerResolveHintType::Username) {
					session->api().request(MTPcontacts_ResolveUsername(
						MTP_flags(0),
						MTP_string(hint->value),
						MTP_string()
					)).done([=](const MTPcontacts_ResolvedPeer &result)
					{
						const auto session = weakSession.get();
						if (!session || cancelled->load()) { latch->countDown(); return; }
						const auto &data = result.data();
						session->data().processUsers(data.vusers());
						session->data().processChats(data.vchats());
						latch->countDown();
					}).fail(onFail).send();
				} else {
					session->api().checkChatInvite(
						hint->value,
						[=](const MTPChatInvite &invite)
						{
							const auto session = weakSession.get();
							if (!session || cancelled->load()) { latch->countDown(); return; }
							invite.match([=](const MTPDchatInvite &data)
							{
							}, [=](const MTPDchatInviteAlready &data)
							{
								session->data().processChat(data.vchat());
							}, [=](const MTPDchatInvitePeek &data)
							{
								session->data().processChat(data.vchat());
							});
							latch->countDown();
						},
						onFail);
				}
			});
			const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
			while (!latch->await(std::chrono::milliseconds(100))) {
				if (cancelled->load()) return;
				if (std::chrono::steady_clock::now() >= deadline) break;
			}
			if (floodWait->load()) {
				for (auto i = 0; i != 200 && !cancelled->load(); ++i) {
					std::this_thread::sleep_for(std::chrono::milliseconds(100));
				}
			}
		}
	});
}

void FilterUtils::importFromLink(const QString &link) {
	if (link.isEmpty()) {
		Ui::Toast::Show(tr::tri_FiltersToastFailFetch(tr::now));
		return;
	}

	const auto request = QNetworkRequest(QUrl(link));
	const auto reply = _manager->get(request);
	const auto failed = std::make_shared<bool>(false);
	const auto body = std::make_shared<QByteArray>();
	reply->setReadBufferSize(64 * 1024);
	const auto collect = [=] {
		constexpr auto limit = 4 * 1024 * 1024;
		if (*failed) return;
		while (reply->bytesAvailable() > 0) {
			const auto chunk = reply->read(std::min<qint64>(64 * 1024, limit + 1 - body->size()));
			if (chunk.isEmpty()) break;
			body->append(chunk);
			if (body->size() > limit) {
				*failed = true;
				reply->abort();
				Ui::Toast::Show(tr::tri_FiltersToastFailImport(tr::now));
				return;
			}
		}
	};
	connect(reply, &QIODevice::readyRead, this, collect);

	connect(
		reply,
		&QNetworkReply::finished,
		this,
		[=]
		{
			collect();
			if (*failed) {
				reply->deleteLater();
				return;
			}

			handleResponse(*body);
			reply->deleteLater();
		});

	connect(
		reply,
		&QNetworkReply::errorOccurred,
		this,
		[=](QNetworkReply::NetworkError e)
		{
			if (*failed) {
				return;
			}
			*failed = true;
			gotFailure(e);
			reply->deleteLater();
		});
}

void FilterUtils::publishFilters() {
	const auto exported = exportFilters();

	auto multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);

	QHttpPart contentPart;
	contentPart.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"content\""));
	contentPart.setBody(exported.toUtf8());

	QHttpPart syntaxPart;
	syntaxPart.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"syntax\""));
	syntaxPart.setBody("json");

	QHttpPart titlePart;
	titlePart.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"title\""));
	titlePart.setBody("TriangleGram Filters");

	multiPart->append(contentPart);
	multiPart->append(syntaxPart);
	multiPart->append(titlePart);

	QNetworkRequest request(QUrl("https://dpaste.com/api/v2/"));

	const auto reply = _manager->post(request, multiPart);
	multiPart->setParent(reply);

	connect(
		reply,
		&QNetworkReply::finished,
		this,
		[=]
		{
			const auto error = reply->error();
			const auto location = reply->header(QNetworkRequest::LocationHeader);

			if (error == QNetworkReply::NoError && location.isValid()) {
				auto url = location.toString();
				url.append(".txt");
				QGuiApplication::clipboard()->setText(url);

				Ui::Toast::Show(tr::lng_stickers_copied(tr::now));
			} else {
				LOG(("Failed to publish filters to dpaste, error: %1").arg(reply->errorString()));

				Ui::Toast::Show(tr::tri_FiltersToastFailPublish(tr::now));
			}
			reply->deleteLater();
		});
}

void FilterUtils::importFromJson(const QByteArray &json) {
    if (json.size() > 4 * 1024 * 1024) {
        Ui::Toast::Show(tr::tri_FiltersToastFailImport(tr::now));
        return;
    }
	auto error = QJsonParseError{0, QJsonParseError::NoError};
	const auto document = QJsonDocument::fromJson(json, &error);

	if (error.error != QJsonParseError::NoError) {
		Ui::Toast::Show(tr::tri_FiltersToastFailImport(tr::now));
		LOG(("FilterUtils: Failed to parse JSON, error: %1"
		).arg(error.errorString()));
		return;
	}
	if (!document.isObject()) {
		Ui::Toast::Show(tr::tri_FiltersToastFailImport(tr::now));
		LOG(("FilterUtils: not an object received in JSON"));
		return;
	}
	const auto changes = prepareChanges(document.object());

	if (!HasChanges(changes)) {
		Ui::Toast::Show(tr::tri_FiltersToastFailNoChanges(tr::now));
		LOG(("FilterUtils: received empty changes"));
		return;
	}

	auto box = Ui::MakeConfirmBox({
		.text = ChangeSummaryText(changes),
		.confirmed = [=](Fn<void()> close) {
			close();
			try {
				applyChanges(changes);
				Ui::Toast::Show(tr::tri_FiltersToastSuccess(tr::now));
			} catch (...) {
				LOG(("FilterUtils: Failed to apply import changes"));
				Ui::Toast::Show(tr::tri_FiltersToastFailImport(tr::now));
			}
		},
		.confirmText = tr::tri_FiltersMenuImport(),
		.title = tr::tri_FiltersSheetTitle(),
	});
	Ui::show(std::move(box));
}

struct BackupExclusion
{
	ID dialogId;
	std::vector<char> filterId;

	QJsonObject toJson() const {
		QJsonObject json;
		json["dialogId"] = dialogId;

		auto hexId = QString(QByteArray(filterId.data(), filterId.size()).toHex());
		if (hexId.length() == 32) {
			hexId.insert(8, '-');
			hexId.insert(13, '-');
			hexId.insert(18, '-');
			hexId.insert(23, '-');
		}
		json["filterId"] = hexId;
		return json;
	}
};

QString FilterUtils::exportFilters() {
	auto createJsonArray = [&](const auto &container)
	{
		QJsonArray jsonArray;
		for (const auto &item : container) {
			jsonArray.append(item.toJson());
		}
		return jsonArray;
	};

	QJsonArray filtersArray;
	QJsonObject jsonObject;
	jsonObject["version"] = BACKUP_VERSION;
	const auto filters = TriangleGramDatabase::getAllRegexFilters();

	for (const auto &item : filters) {
		QJsonObject filterJson;
		filterJson["caseInsensitive"] = item.caseInsensitive;
		if (item.dialogId.has_value()) {
			filterJson["dialogId"] = item.dialogId.value();
		} else {
			filterJson["dialogId"] = QJsonValue();
		}
		filterJson["enabled"] = item.enabled;
		filterJson["reversed"] = item.reversed;
		filterJson["text"] = QString::fromStdString(item.text);

		auto hexId = QString(QByteArray(item.id.data(), item.id.size()).toHex());
		if (hexId.length() == 32) {
			hexId.insert(8, '-');
			hexId.insert(13, '-');
			hexId.insert(18, '-');
			hexId.insert(23, '-');
		}
		filterJson["id"] = hexId;
		filtersArray.append(filterJson);
	}
	jsonObject["filters"] = filtersArray;

	const auto excl = TriangleGramDatabase::getAllFiltersExclusions();


	std::vector<BackupExclusion> exclusions;
	exclusions.reserve(excl.size());

	for (const auto &item : excl) {
		exclusions.push_back(BackupExclusion{item.dialogId, item.filterId});
	}

	jsonObject["exclusions"] = createJsonArray(exclusions);
	jsonObject["removeFiltersById"] = QJsonValue();
	jsonObject["removeExclusions"] = QJsonValue();

	QJsonObject peers;
	for (const auto &item : filters) {
		const auto &session = currentSession();
		if (!item.dialogId.has_value()) {
			continue;
		}
		if (const auto peer = LoadedPeerFromDialogId(&session->data(), item.dialogId.value())) {
			if (!peer->username().isEmpty()) {
				QString key = QString::number(item.dialogId.value());
				peers[key] = peer->username();
			}
		}
	}
	jsonObject["peers"] = peers;


	QJsonDocument jsonDoc(jsonObject);
	QByteArray jsonData = jsonDoc.toJson(QJsonDocument::Indented);
	return QString::fromUtf8(jsonData);
}


int typeOfMessage(const HistoryItem *item) {
	if (item->isSponsored()) {
		return 0;
	}

	if (item->showSimilarChannels()) {
		return 27;
	}

	if (!item->isService()) {
		if (item->richPage()) {
			return 36;
		}
		if (const auto media = item->media()) {
			if (const auto invoice = media->invoice()) {
				if (invoice->isPaidMedia) {
					return 29;
				}
				if (Data::HasUnpaidMedia(*invoice)) {
					return 20;
				}
			}
			if (media->giveawayStart()) {
				return 26;
			}
			if (media->giveawayResults()) {
				return 28;
			}
			if (dynamic_cast<Data::MediaDice*>(media)) {
				return 15;
			}
			if (media->photo()) {
				return 1;
			}
			if (media->location()) {
				return 4;
			}
			if (media->sharedContact()) {
				return 12;
			}
			if (media->poll() || media->todolist()) {
				return 17;
			}
			if (media->storyId().valid()) {
				if (media->storyMention()) {
					return 24;
				}
				return 23;
			}
			if (const auto document = media->document()) {
				if (document->round()) {
					return 5;
				}
				if (document->isVideoFile()) {
					return 3;
				}
				if (document->isVoiceMessage()) {
					return 2;
				}
				if (document->isAudioFile()) {
					return 14;
				}
				if (document->isAnimation()) {
					return 8;
				}
				if (document->sticker()) {
					if (document->isAnimation()) {
						return 15;
					}
					return 13;
				}
				return 9;
			}
			if (media->game() || media->invoice() || media->webpage()) {
				return 0;
			}
		} else {
			if (item->isOnlyEmojiAndSpaces()) {
				return 19;
			}
			return 0;
		}
	} else {
		if (const auto media = item->media()) {
			if (media->call()) {
				return 16;
			}
			if (media->photo() && !item->isUserpicSuggestion()) {
				return 11;
			}
			if (media->photo() && item->isUserpicSuggestion()) {
				return 21;
			}
			if (media->paper()) {
				return 22;
			}
			if (const auto gift = media->gift()) {
				if (gift->type == Data::GiftType::Premium) {
					if (gift->channel) {
						return 25;
					}
					return 18;
				}
				if (gift->type == Data::GiftType::Credits
					|| gift->type == Data::GiftType::StarGift
					|| gift->type == Data::GiftType::Ton) {
					return 30;
				}
				if (gift->type == Data::GiftType::ChatTheme) {
					return 31;
				}
				if (gift->type == Data::GiftType::BirthdaySuggest) {
					return 32;
				}
				if (gift->type == Data::GiftType::GiftOffer) {
					return 33;
				}
			}
		}
		if (item->Get<HistoryServiceGiveawayResults>()) {
			return 28;
		}
		if (item->Get<HistoryServiceNoForwardsRequest>()) {
			return 35;
		}
		if (item->Get<HistoryServiceCommunityAdded>()) {
			return 37;
		}
		if (const auto finish = item->Get<HistoryServiceSuggestFinish>();
			finish
			&& finish->refundType != SuggestRefundType::None
			&& !finish->price.empty()) {
			return 34;
		}
		return 10;
	}
	return 0;
}

QString extractSingle(const not_null<HistoryItem*> item) {
	const auto original = item->originalText();
	QString text(original.text);
	if (!original.entities.empty()) {
		for (const auto &entity : original.entities) {
			if (entity.type() == EntityType::Url) {
				text.append("\n");
				text.append(original.text.mid(entity.offset(), entity.length()));
			} else if (entity.type() == EntityType::CustomUrl) {
				text.append("\n");
				text.append(entity.data());
			}
		}
	}

	return text;
}

QString FilterUtils::extractAllText(const not_null<HistoryItem*> item, const Data::Group *group) {
	auto text = QString();
	if (group) {
		for (const auto &groupItem : group->items) {
			const auto res = extractSingle(groupItem).trimmed();
			if (!res.isEmpty()) {
				text.append(res).append("\n");
			}
		}
	} else {
		text = extractSingle(item).trimmed();
	}

	if (const auto markup = item->Get<HistoryMessageReplyMarkup>()) {
		if (!markup->data.isNull()) {
			for (const auto &row : markup->data.rows) {
				for (const auto &button : row) {
					text.append("<button>").append(button.text).append(" ").append(qs(button.data)).append("</button>");
					text.append("\n");
				}
			}
		}
	}

	text.append("\n").append("<type>").append(QString::number(typeOfMessage(item))).append("</type>");

	return text;
}

void FilterUtils::handleResponse(const QByteArray &response) {
	if (response.size() > 4 * 1024 * 1024) {
		Ui::Toast::Show(tr::tri_FiltersToastFailImport(tr::now));
		return;
	}
	try {
		importFromJson(response);
	} catch (...) {
		LOG(("FilterUtils: Failed to apply response"));
		Ui::Toast::Show(tr::tri_FiltersToastFailImport(tr::now));
	}
}

void FilterUtils::gotFailure(const QNetworkReply::NetworkError &error) {
	LOG(("FilterUtils: Error %1").arg(error));
	Ui::Toast::Show(tr::tri_FiltersToastFailFetch(tr::now));
}

ApplyChanges FilterUtils::prepareChanges(const QJsonObject &root) {
	const auto version = root.value("version");

	if (version.toInt() > BACKUP_VERSION) {
		return {};
	}


	const auto existingFilters = TriangleGramDatabase::getAllRegexFilters();
	const auto existingExclusions = TriangleGramDatabase::getAllFiltersExclusions();

	std::vector<RegexFilter> filtersOverrides;
	std::map<std::vector<char>, RegexFilter> newFilters;
	std::vector<RegexFilterGlobalExclusion> newExclusions;
	std::vector<std::vector<char>> removeFiltersById;
	std::vector<RegexFilterGlobalExclusion> removeExclusions;
	std::vector<QString> peersToBeResolved;


	if (const auto &filters = root.value("filters").toArray(); !filters.isEmpty()) {
		for (const auto &filterRef : filters) {
			if (const auto filter = filterRef.toObject(); !filter.isEmpty()) {
				RegexFilter regex;
				regex.caseInsensitive = filter.value("caseInsensitive").toBool();

				const auto dialogIdValue = filter.value("dialogId");
				if (!dialogIdValue.isNull()) {
					regex.dialogId = filter.value("dialogId").toVariant().toLongLong();
				} else {
					regex.dialogId = std::nullopt;
				}
				regex.enabled = filter.value("enabled").toBool();

				regex.id = ParseFilterId(filter.value("id").toString());
				if (regex.id.empty()) {
					continue;
				}

				regex.reversed = filter.value("reversed").toBool();
				regex.text = filter.value("text").toString().toStdString();


				auto it = std::ranges::find_if(existingFilters,
											   [&regex](const RegexFilter &f)
											   {
												   return f.id == regex.id;
											   });
				if (it != existingFilters.end()) {
					const RegexFilter &existing = *it;
					if (existing != regex) {
						filtersOverrides.push_back(std::move(regex));
					}
				} else {
					newFilters[regex.id] = std::move(regex);
				}
			}
		}
	}

	if (const auto exclusions = root.value("exclusions").toArray(); !exclusions.isEmpty()) {
		for (const auto &exclusionRef : exclusions) {
			if (const auto exclusion = exclusionRef.toObject(); !exclusion.isEmpty()) {
				RegexFilterGlobalExclusion regex;

				regex.dialogId = exclusion.value("dialogId").toVariant().toLongLong();

				regex.filterId = ParseFilterId(exclusion.value("filterId").toString());
				if (regex.filterId.empty()) {
					continue;
				}

				auto it = std::ranges::find_if(
					existingExclusions,
					[&regex](const RegexFilterGlobalExclusion &f)
					{
						return f.dialogId == regex.dialogId && f.filterId == regex.filterId;
					});

				if (it == existingExclusions.end()) {
					newExclusions.push_back(std::move(regex));
				}
			}
		}
	}

	if (const auto removeFiltersByIdJson = root.value("removeFiltersById").toArray(); !removeFiltersByIdJson.
		isEmpty()) {
		for (const auto &filterRef : removeFiltersByIdJson) {
			const auto filterId = ParseFilterId(filterRef.toString());
			if (filterId.empty()) {
				continue;
			}

			const auto exists = std::ranges::any_of(
				existingFilters,
				[&](const RegexFilter &f)
				{
					return f.id == filterId;
				});
			if (exists) {
				removeFiltersById.push_back(filterId);
			}
		}
	}

	if (const auto removeExclusionsJson = root.value("removeExclusions").toArray(); !removeExclusionsJson.isEmpty()) {
		for (const auto &exclusionRef : removeExclusionsJson) {
			const auto exclusionObj = exclusionRef.toObject();
			const qint64 dialogId = exclusionObj.value("dialogId").toVariant().toLongLong();

			const auto filterId = ParseFilterId(exclusionObj.value("filterId").toString());
			if (filterId.empty()) {
				continue;
			}

			const bool exists = std::ranges::any_of(
				existingExclusions,
				[&](const RegexFilterGlobalExclusion &x)
				{
					return x.filterId == filterId && x.dialogId == dialogId;
				});

			if (exists) {
				RegexFilterGlobalExclusion regex;
				regex.dialogId = dialogId;
				regex.filterId = filterId;
				removeExclusions.push_back(regex);
			}
		}
	}

	if (const auto peersJson = root.value("peers").toObject(); !peersJson.isEmpty()) {
		for (const auto &dialogIdStr : peersJson.keys()) {
			bool parsed;
			const auto dialogId = dialogIdStr.toLongLong(&parsed);

			PeerData *peerMaybe = nullptr;
			if (parsed) {
				for (const auto &[index, account] : Core::App().domain().accounts()) {
					if (const auto session = account->maybeSession()) {
						if (const auto peer = LoadedPeerFromDialogId(&session->data(), dialogId)) {
							peerMaybe = peer;
							break;
						}
					}
				}
			}

			if (!peerMaybe) {
				const auto resolverHint = peersJson.value(dialogIdStr).toString();
				peersToBeResolved.push_back(resolverHint);
			}
		}
	}

	ApplyChanges changes;
	for (auto &filter : newFilters) {
		changes.newFilters.push_back(std::move(filter.second));
	}
	changes.removeFiltersById = std::move(removeFiltersById);
	changes.filtersOverrides = std::move(filtersOverrides);
	changes.newExclusions = std::move(newExclusions);
	changes.removeExclusions = std::move(removeExclusions);
	changes.peersToBeResolved = std::move(peersToBeResolved);

	return changes;
}

void FilterUtils::applyChanges(const ApplyChanges &changes) {
	if (!changes.newFilters.empty()) {
		for (const auto &filter : changes.newFilters) {
			TriangleGramDatabase::addRegexFilter(filter);
		}
	}

	if (!changes.removeFiltersById.empty()) {
		for (const auto &id : changes.removeFiltersById) {
			TriangleGramDatabase::deleteExclusionsByFilterId(id);
			TriangleGramDatabase::deleteFilter(id);
		}
	}

	if (!changes.filtersOverrides.empty()) {
		for (const auto &filter : changes.filtersOverrides) {
			TriangleGramDatabase::updateRegexFilter(filter);
		}
	}

	if (!changes.newExclusions.empty()) {
		for (const auto &exclusion : changes.newExclusions) {
			TriangleGramDatabase::addRegexExclusion(exclusion);
		}
	}

	if (!changes.removeExclusions.empty()) {
		for (const auto &exclusion : changes.removeExclusions) {
			TriangleGramDatabase::deleteExclusion(exclusion.dialogId, exclusion.filterId);
		}
	}

	if (!changes.peersToBeResolved.empty()) {
		ResolveFilterBackupPeers(changes.peersToBeResolved);
	}

	FiltersCacheController::rebuildCache();
	crl::on_main([]
	{
		FiltersCacheController::fireUpdate();
	});
}
