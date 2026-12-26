#pragma once

#include "core/mime_type.h"
#include "data/data_chat_participant_status.h"
#include "storage/storage_media_prepare.h"

#include <QtCore/QMimeData>
#include <QtCore/QUrl>
#include <algorithm>

namespace HistoryView {

[[nodiscard]] inline Storage::MimeDataState AttachmentDropState(
		not_null<PeerData*> peer,
		const QMimeData *data) {
	using State = Storage::MimeDataState;
	const auto state = Storage::ComputeMimeDataState(data);
	if (state == State::None) {
		return state;
	}
	const auto files = Data::CanSend(peer, ChatRestriction::SendFiles, false);
	if (state == State::Image || state == State::PhotoFiles) {
		const auto photos = Data::CanSend(peer, ChatRestriction::SendPhotos, false);
		if (photos && files) {
			return state;
		} else if (photos) {
			return State::Image;
		} else if (files) {
			return State::Files;
		}
		if (state == State::PhotoFiles
			&& Data::CanSend(peer, ChatRestriction::SendStickers, false)) {
			const auto urls = Core::ReadMimeUrls(data);
			if (!urls.empty() && std::all_of(urls.begin(), urls.end(), [](const QUrl &url) {
				return url.path().endsWith(QLatin1String(".webp"), Qt::CaseInsensitive);
			})) {
				return State::Files;
			}
		}
		return State::None;
	}
	if (!files) {
		if (state == State::MediaFiles) {
			return State::Media;
		} else if (state == State::FilesArchive || state == State::Folder) {
			return State::Files;
		}
	}
	return state;
}

[[nodiscard]] inline bool CanPasteAttachment(
		not_null<PeerData*> peer,
		not_null<const QMimeData*> data) {
	if (!Core::CanSendFiles(data)) {
		return false;
	}
	if (data->hasImage()) {
		return Data::CanSendAnyOf(
			peer,
			ChatRestriction::SendPhotos | ChatRestriction::SendFiles,
			false);
	}
	return Data::CanSendAnyOf(peer, Data::FilesSendRestrictions(), false);
}

}
