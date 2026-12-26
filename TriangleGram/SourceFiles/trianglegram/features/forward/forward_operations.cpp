#include "trianglegram/features/forward/forward_operations.h"

#include "apiwrap.h"
#include "api/api_common.h"
#include "base/random.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "data/data_session.h"
#include "history/history_item.h"
#include "history/history.h"
#include "iv/iv_rich_page.h"
#include "storage/storage_account.h"
#include "storage/file_upload.h"
#include "ui/chat/attach/attach_prepare.h"
#include "crl/crl_async.h"
#include "crl/crl_on_main.h"
#include <QDir>
#include <QFile>
#include <QTimer>

namespace TriangleGramForward {
namespace {

class MediaOperation;
std::map<const Main::Session*, std::vector<std::shared_ptr<MediaOperation>>> Operations;

class MediaOperation final : public Operation, public std::enable_shared_from_this<MediaOperation> {
public:
    explicit MediaOperation(not_null<Main::Session*> session)
    : session(session), identity(session.get()) {
    }

    void arm(int milliseconds) {
        const auto weak = weak_from_this();
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &timer, [weak] {
            if (const auto self = weak.lock(); self && self->alive) self->complete();
        });
        timer.start(milliseconds);
    }

    void retire() {
        alive = false;
        timer.stop();
        lifetime.destroy();
        view.reset();
        const auto self = shared_from_this();
        crl::on_main([self] {
            const auto i = Operations.find(self->identity);
            if (i == Operations.end()) return;
            auto &list = i->second;
            list.erase(std::remove(list.begin(), list.end(), self), list.end());
            if (list.empty()) Operations.erase(i);
        });
    }

    void cancel() override {
        if (!alive) return;
        onPath = nullptr;
        onUpload = nullptr;
        onPage = nullptr;
        retire();
    }

    void complete(QString path = {}, UploadedMedia uploaded = {}, std::shared_ptr<const Iv::RichPage> page = nullptr) {
        if (!alive || completing) return;
        completing = true;
        const auto weak = weak_from_this();
        crl::on_main([weak, path = std::move(path), uploaded, page = std::move(page)]() mutable {
            const auto self = weak.lock();
            if (!self || !self->alive) return;
            auto pathCallback = std::move(self->onPath);
            auto uploadCallback = std::move(self->onUpload);
            auto pageCallback = std::move(self->onPage);
            self->retire();
            if (pathCallback) pathCallback(std::move(path));
            if (uploadCallback) uploadCallback(uploaded);
            if (pageCallback) pageCallback(std::move(page));
        });
    }

    void documentReady(DocumentId id) {
        const auto strong = session.get();
        if (!alive || !strong) return;
        const auto data = strong->data().document(id);
        if (data->loading()) return;
        const auto path = data->filepath(true);
        const auto file = QFileInfo(path);
        complete(file.isFile() && file.size() == data->size ? path : QString());
    }

    base::weak_ptr<Main::Session> session;
    const Main::Session *identity;
    bool alive = true;
    bool completing = false;
    QTimer timer;
    rpl::lifetime lifetime;
    std::shared_ptr<Data::PhotoMedia> view;
    Fn<void(QString)> onPath;
    Fn<void(UploadedMedia)> onUpload;
    Fn<void(std::shared_ptr<const Iv::RichPage>)> onPage;
};

std::shared_ptr<MediaOperation> MakeOperation(not_null<Main::Session*> session, int timeout) {
    auto result = std::make_shared<MediaOperation>(session);
    Operations[session.get()].push_back(result);
    result->arm(timeout);
    return result;
}

MTPInputMedia UploadedInputMedia(
        const std::shared_ptr<FilePrepareResult> &prepared,
        const Api::RemoteFileInfo &info) {
    if (prepared->type == SendMediaType::Photo) {
        return MTP_inputMediaUploadedPhoto(MTP_flags(0), info.file,
            MTP_vector<MTPInputDocument>(), MTP_int(0), MTPInputDocument());
    }
    auto attributes = QVector<MTPDocumentAttribute>();
    prepared->document.match([&](const MTPDdocument &data) {
        attributes = data.vattributes().v;
    }, [](const auto &) {});
    if (attributes.isEmpty()) attributes.push_back(MTP_documentAttributeFilename(MTP_string(prepared->filename)));
    using Flag = MTPDinputMediaUploadedDocument::Flag;
    auto flags = MTPDinputMediaUploadedDocument::Flags();
    if (prepared->forceFile) flags |= Flag::f_force_file;
    if (info.thumb) flags |= Flag::f_thumb;
    return MTP_inputMediaUploadedDocument(MTP_flags(flags), info.file,
        info.thumb.value_or(MTPInputFile()), MTP_string(prepared->filemime),
        MTP_vector<MTPDocumentAttribute>(std::move(attributes)), MTP_vector<MTPInputDocument>(),
        MTPInputPhoto(), MTP_int(0), MTP_int(0));
}

}

void CancelOperations(const Main::Session &session) {
    const auto i = Operations.find(&session);
    if (i == Operations.end()) return;
    const auto list = std::move(i->second);
    Operations.erase(i);
    for (const auto &operation : list) operation->cancel();
}

std::shared_ptr<Operation> LoadMedia(
        not_null<Main::Session*> session,
        DocumentId document,
        PhotoId photo,
        Data::FileOrigin origin,
        Fn<void(QString)> done) {
    const auto op = MakeOperation(session, 15 * 60 * 1000);
    op->onPath = std::move(done);
    const auto weak = op->weak_from_this();
    if (document) {
        const auto data = session->data().document(document);
        session->data().documentLoadProgress() | rpl::on_next([weak, document](not_null<DocumentData*> changed) {
            if (changed->id != document) return;
            if (const auto self = weak.lock()) self->documentReady(document);
        }, op->lifetime);
        const auto path = data->filepath(true);
        if (QFileInfo(path).isFile() && QFileInfo(path).size() == data->size) {
            crl::on_main([weak, path] { if (const auto self = weak.lock()) self->complete(path); });
        } else if (!data->loading()) {
            const auto directory = session->local().tempDirectory();
            const auto target = QDir(directory).filePath(QString::number(base::RandomValue<uint64>()) + u".forward"_q);
            auto reservation = QFile(target);
            if (!QDir().mkpath(directory) || !reservation.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
                crl::on_main([weak] { if (const auto self = weak.lock()) self->complete(); });
            } else {
                reservation.close();
                data->save(origin, target);
                op->documentReady(document);
            }
        }
    } else if (photo) {
        const auto data = session->data().photo(photo);
        op->view = data->createMediaView();
        const auto directory = session->local().tempDirectory();
        const auto target = QDir(directory).filePath(QString::number(base::RandomValue<uint64>()) + u".jpg"_q);
        const auto check = [weak, target] {
            const auto self = weak.lock();
            if (!self || !self->alive || !self->view || !self->view->loaded()) return;
            self->view->saveToFile(target);
            self->complete(QFileInfo(target).isFile() ? target : QString());
        };
        session->downloaderTaskFinished() | rpl::on_next(check, op->lifetime);
        if (op->view && QDir().mkpath(directory)) {
            op->view->wanted(Data::PhotoSize::Large, origin);
            crl::on_main(check);
        } else {
            crl::on_main([weak] { if (const auto self = weak.lock()) self->complete(); });
        }
    } else {
        crl::on_main([weak] { if (const auto self = weak.lock()) self->complete(); });
    }
    return op;
}

std::shared_ptr<Operation> UploadMedia(
        not_null<Main::Session*> session,
        PeerId peer,
        const QString &path,
        SendMediaType type,
        bool forceFile,
        const QString &displayName,
        Fn<void(UploadedMedia)> done) {
    const auto op = MakeOperation(session, 30 * 60 * 1000);
    op->onUpload = std::move(done);
    const auto weak = op->weak_from_this();
    const auto task = std::make_shared<FileLoadTask>(FileLoadTask::Args{
        .session = session, .filepath = path, .type = type,
        .to = FileLoadTo(peer, Api::SendOptions(), FullReplyTo(), MsgId()),
        .forceFile = forceFile, .sendLargePhotos = (type == SendMediaType::Photo),
        .displayName = displayName,
    });
    crl::async([weak, task, peer] {
        task->process({.generateGoodThumbnail = false});
        const auto prepared = task->peekResult();
        crl::on_main([weak, prepared, peer] {
            const auto self = weak.lock();
            if (!self || !self->alive) return;
            const auto session = self->session.get();
            if (!session || !prepared || prepared->filesize <= 0) { self->complete(); return; }
            const auto uploadId = FullMsgId(peer, session->data().nextLocalMessageId());
            const auto failed = [weak, uploadId](FullMsgId id) {
                if (id != uploadId) return;
                if (const auto self = weak.lock()) self->complete();
            };
            const auto ready = [weak, uploadId, peer, prepared](const Storage::UploadedMedia &data) {
                if (data.fullId != uploadId) return;
                const auto self = weak.lock();
                if (!self || !self->alive) return;
                self->lifetime.destroy();
                const auto session = self->session.get();
                if (!session) { self->complete(); return; }
                session->api().request(MTPmessages_UploadMedia(MTP_flags(0), MTPstring(),
                    session->data().peer(peer)->input(), UploadedInputMedia(prepared, data.info)))
                .done([weak](const MTPMessageMedia &media) {
                    const auto self = weak.lock();
                    if (!self || !self->alive) return;
                    const auto session = self->session.get();
                    if (!session) { self->complete(); return; }
                    auto result = UploadedMedia();
                    media.match([&](const MTPDmessageMediaPhoto &data) {
                        if (const auto value = data.vphoto(); value && value->type() == mtpc_photo) result.photo = session->data().processPhoto(*value)->id;
                    }, [&](const MTPDmessageMediaDocument &data) {
                        if (const auto value = data.vdocument(); value && value->type() == mtpc_document) result.document = session->data().processDocument(*value)->id;
                    }, [](const auto &) {});
                    self->complete({}, result);
                }).fail([weak] { if (const auto self = weak.lock()) self->complete(); }).send();
            };
            session->uploader().photoReady() | rpl::on_next(ready, self->lifetime);
            session->uploader().documentReady() | rpl::on_next(ready, self->lifetime);
            session->uploader().photoFailed() | rpl::on_next(failed, self->lifetime);
            session->uploader().documentFailed() | rpl::on_next(failed, self->lifetime);
            session->uploader().upload(uploadId, prepared);
        });
    });
    return op;
}

std::shared_ptr<Operation> LoadRichPage(
        not_null<Main::Session*> session,
        FullMsgId itemId,
        Fn<void(std::shared_ptr<const Iv::RichPage>)> done) {
    const auto self = MakeOperation(session, 60 * 1000);
    self->onPage = std::move(done);
    const auto weak = self->weak_from_this();
    crl::on_main([weak, itemId] {
        const auto self = weak.lock();
        if (!self || !self->alive) return;
        const auto session = self->session.get();
        if (!session) { self->complete(); return; }
        const auto resolved = std::make_shared<std::shared_ptr<const Iv::RichPage>>();

		const auto item = session->data().message(itemId);
		if (!item) {
			self->complete({}, {}, *resolved);
			return;
		}
		if (const auto full = item->fullRichPage()) {
			*resolved = full;
			self->complete({}, {}, *resolved);
			return;
		}

		const auto page = item->richPage();
		if (!page) {
			self->complete({}, {}, *resolved);
			return;
		}
		if (!page->part || item->isLocal() || item->isDeleted()) {
			*resolved = page;
			self->complete({}, {}, *resolved);
			return;
		}

		const auto peer = item->history()->peer;
		const auto sourcePeer = peer->id;

		session->api().request(MTPmessages_GetRichMessage(
			peer->input(),
			MTP_int(itemId.msg)
		)).done([weak, itemId, sourcePeer](const MTPmessages_Messages &result)
		{
			const auto self = weak.lock();
			if (!self || !self->alive) return;
			const auto session = self->session.get();
			if (!session) { self->complete(); return; }
			const auto peer = session->data().peer(sourcePeer);
			auto full = std::shared_ptr<const Iv::RichPage>();
			const auto process = [&](const auto &data)
			{
				session->data().processUsers(data.vusers());
				session->data().processChats(data.vchats());
				peer->processTopics(data.vtopics());
				for (const auto &message : data.vmessages().v) {
					if (message.type() != mtpc_message) {
						continue;
					}
					const auto &fields = message.c_message();
					if (MsgId(fields.vid().v) != itemId.msg) {
						continue;
					}
					if (const auto richMessage = fields.vrich_message()) {
						full = Iv::ParseRichPage(session, *richMessage);
					}
					break;
				}
			};
			result.match([](const MTPDmessages_messagesNotModified &)
						 {
						 },
						 [&](const MTPDmessages_channelMessages &data)
						 {
							 process(data);
							 if (const auto channel = peer->asChannel()) {
								 channel->ptsReceived(data.vpts().v);
							 }
						 },
						 [&](const auto &data)
						 {
							 process(data);
						 });
			if (full) {
				if (const auto current = session->data().message(itemId)) {
					current->setFullRichPage(full);
				}

			}
			self->complete({}, {}, std::move(full));
		}).fail([weak](const MTP::Error &)
		{
			if (const auto self = weak.lock()) self->complete();
		}).send();
    });
    return self;
}

}
