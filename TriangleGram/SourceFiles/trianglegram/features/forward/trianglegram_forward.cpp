// Copyright @Radolyn, 2026
#include "trianglegram/features/forward/trianglegram_forward.h"

#include "apiwrap.h"
#include "api/api_sending.h"
#include "data/data_photo_media.h"
#include "crl/crl_async.h"
#include "crl/crl_on_main.h"
#include <QTimer>
#include <QFile>
#include <QFileInfo>
#include <set>
#include "lang_auto.h"
#include "trianglegram/features/forward/trianglegram_forward_rich.h"
#include "trianglegram/features/forward/trianglegram_sync.h"
#include "trianglegram/utils/telegram_helpers.h"
#include "base/random.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_changes.h"
#include "data/data_document.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "history/history_item.h"
#include "storage/localimageloader.h"
#include "storage/storage_account.h"
#include "storage/storage_media_prepare.h"
#include "styles/style_boxes.h"
#include "ui/chat/attach/attach_prepare.h"
#include "ui/text/text_utilities.h"


namespace TriangleGramForward {
namespace {

struct ForwardChunk {
    bool custom = false;
    MessageIdsList ids;
};

class ForwardJob;
using JobKey = std::pair<const Main::Session*, PeerId>;
std::map<JobKey, std::shared_ptr<ForwardJob>> Jobs;

class ForwardJob final : public std::enable_shared_from_this<ForwardJob> {
public:
    enum class State { Preparing, Downloading, Sending, Finished };
    base::weak_ptr<Main::Session> session;
    const Main::Session *identity = nullptr;
    PeerId peer;
    PeerId sendAs;
    Api::SendOptions options;
    FullReplyTo replyTo;
    bool clearDraft = true;
    bool generateLocal = true;
    Data::ForwardOptions forwardOptions = Data::ForwardOptions::PreserveInfo;
    std::vector<ForwardChunk> chunks;
    size_t chunkIndex = 0;
    size_t itemIndex = 0;
    int totalMessages = 0;
    int sentMessages = 0;
    State state = State::Preparing;
    bool alive = true;
    int generation = 0;
    QTimer timeout;
    rpl::lifetime waitLifetime;
    std::shared_ptr<Operation> operation;
    MessageIdsList batch;
    std::vector<QString> paths;
    size_t loadingIndex = 0;
    std::set<FullMsgId> pending;
    int expected = 0;
    int assigned = 0;
    int acknowledged = 0;
    int advancing = 0;

    Api::SendAction action(not_null<Main::Session*> session) const {
        auto result = Api::SendAction(session->data().history(peer), options);
        result.options.sendAs = sendAs ? session->data().peer(sendAs).get() : nullptr;
        result.replyTo = replyTo;
        result.clearDraft = clearDraft;
        result.generateLocal = generateLocal;
        return result;
    }

    void notify(State value) {
        state = value;
        if (const auto strong = session.get()) {
            strong->changes().peerUpdated(strong->data().peer(peer), Data::PeerUpdate::Flag::Rights);
        }
    }

    void finish() {
        if (!alive) return;
        alive = false;
        ++generation;
        timeout.stop();
        waitLifetime.destroy();
        if (const auto old = std::exchange(operation, nullptr)) old->cancel();
        notify(State::Finished);
        const auto self = shared_from_this();
        crl::on_main([self] {
            const auto i = Jobs.find({self->identity, self->peer});
            if (i != Jobs.end() && i->second == self) Jobs.erase(i);
        });
    }

    void advance() {
        if (!alive) return;
        const auto strong = session.get();
        if (!strong) { finish(); return; }
        while (chunkIndex < chunks.size() && itemIndex == chunks[chunkIndex].ids.size()) {
            ++chunkIndex;
            itemIndex = 0;
        }
        if (chunkIndex == chunks.size()) { finish(); return; }
        auto &chunk = chunks[chunkIndex];
        if (!chunk.custom) {
            auto items = std::vector<not_null<HistoryItem*>>();
            for (size_t i = itemIndex; i != chunk.ids.size(); ++i) {
                if (const auto item = strong->data().message(chunk.ids[i])) {
                    if (isTriForwardNeeded(item) || isFullTriForwardNeeded(item)) { chunk.custom = true; break; }
                    items.push_back(item);
                }
            }
            if (!chunk.custom) {
                if (items.empty()) { itemIndex = chunk.ids.size(); advance(); return; }
                advancing = int(chunk.ids.size() - itemIndex);
                notify(State::Sending);
                const auto weak = weak_from_this();
                arm(5 * 60 * 1000);
                strong->api().forwardMessages(Data::ResolvedForwardDraft(items, forwardOptions), action(strong), [weak] {
                    if (const auto self = weak.lock(); self && self->alive) self->nextBatch();
                });
                return;
            }
        }
        const auto item = strong->data().message(chunk.ids[itemIndex]);
        if (!item) { ++itemIndex; ++sentMessages; advance(); return; }
        batch = {item->fullId()};
        advancing = 1;
        if (item->richPage()) {
            notify(State::Downloading);
            const auto weak = weak_from_this();
            operation = PrepareRichMessage(strong, item->fullId(), peer, [weak](PreparedRichMessage prepared) {
                const auto self = weak.lock();
                if (!self || !self->alive) return;
                const auto session = self->session.get();
                if (!session) { self->finish(); return; }
                if (prepared.page && prepared.serialized) {
                    const auto localId = session->data().nextLocalMessageId();
                    self->beginWait(1);
                    self->assignedId(FullMsgId(self->peer, localId));
                    session->api().sendRichMessage(std::move(prepared.page), *prepared.serialized, self->action(session), localId);
                } else {
                    self->sendPlain();
                }
            });
            return;
        }
        if (mediaDownloadable(item->media()) && item->groupId()) {
            for (auto i = itemIndex + 1; i != chunk.ids.size() && batch.size() < 10; ++i) {
                const auto next = strong->data().message(chunk.ids[i]);
                if (!next || next->groupId() != item->groupId() || !mediaDownloadable(next->media())) break;
                batch.push_back(next->fullId());
                ++advancing;
            }
        }
        paths.clear();
        loadingIndex = 0;
        loadNext();
    }

    void arm(int milliseconds) {
        timeout.stop();
        timeout.setSingleShot(true);
        timeout.start(milliseconds);
    }

    void nextBatch() {
        if (!alive) return;
        timeout.stop();
        waitLifetime.destroy();
        operation.reset();
        sentMessages += advancing;
        itemIndex += advancing;
        const auto weak = weak_from_this();
        crl::on_main([weak] { if (const auto self = weak.lock()) self->advance(); });
    }

    void beginWait(int count) {
        ++generation;
        pending.clear();
        expected = count;
        assigned = acknowledged = 0;
        waitLifetime.destroy();
        notify(State::Sending);
        const auto weak = weak_from_this();
        const auto stamp = generation;
        if (const auto strong = session.get()) {
            strong->data().itemIdChanged() | rpl::on_next([weak, stamp](const Data::Session::IdChange &change) {
                const auto self = weak.lock();
                if (!self || !self->alive || self->generation != stamp) return;
                if (self->pending.erase(FullMsgId(change.newId.peer, change.oldId))) {
                    ++self->acknowledged;
                    if (self->assigned == self->expected && self->acknowledged == self->expected) self->nextBatch();
                }
            }, waitLifetime);
        }
        arm(30 * 60 * 1000);
    }

    void assignedId(FullMsgId id) {
        if (!alive || id.peer != peer) return;
        if (pending.insert(id).second) ++assigned;
    }

    void loadNext() {
        if (!alive) return;
        const auto strong = session.get();
        if (!strong) { finish(); return; }
        if (loadingIndex == batch.size()) { prepareFiles(); return; }
        const auto item = strong->data().message(batch[loadingIndex]);
        const auto media = item ? item->media() : nullptr;
        const auto document = media ? media->document() : nullptr;
        const auto photo = media ? media->photo() : nullptr;
        if ((!document && !photo) || (document && document->sticker())) {
            paths.push_back({});
            ++loadingIndex;
            loadNext();
            return;
        }
        notify(State::Downloading);
        const auto weak = weak_from_this();
        operation = LoadMedia(strong, document ? document->id : DocumentId(), photo ? photo->id : PhotoId(),
            item->fullId(), [weak](QString path) {
                const auto self = weak.lock();
                if (!self || !self->alive) return;
                if (path.isEmpty()) { self->finish(); return; }
                self->paths.push_back(std::move(path));
                ++self->loadingIndex;
                self->loadNext();
            });
    }

    Api::MessageToSend message(not_null<Main::Session*> session, not_null<HistoryItem*> item) const {
        auto result = Api::MessageToSend(action(session));
        result.action.options.invertCaption = item->invertMedia();
        result.action.options.scheduled = 0;
        result.action.options.suggest = {};
        result.action.options.effectId = 0;
        if (forwardOptions != Data::ForwardOptions::NoNamesAndCaptions) result.textWithTags = extractText(item);
        return result;
    }

    void sendPlain() {
        if (!alive) return;
        const auto strong = session.get();
        const auto item = strong ? strong->data().message(batch.front()) : nullptr;
        if (!strong || !item) { finish(); return; }
        auto outgoing = message(strong, item);
        const auto media = item->media();
        const auto document = media ? media->document() : nullptr;
        if (outgoing.textWithTags.empty() && !(document && document->sticker())) { nextBatch(); return; }
        const auto localId = strong->data().nextLocalMessageId();
        beginWait(1);
        assignedId(FullMsgId(peer, localId));
        if (document && document->sticker()) Api::SendExistingDocument(std::move(outgoing), document, localId);
        else strong->api().sendMessage(std::move(outgoing), localId);
    }

    void prepareFiles() {
        const auto strong = session.get();
        const auto item = strong ? strong->data().message(batch.front()) : nullptr;
        if (!alive || !strong || !item) { finish(); return; }
        const auto media = item->media();
        const auto document = media ? media->document() : nullptr;
        if (!mediaDownloadable(media) || (document && document->sticker())) { sendPlain(); return; }
        const auto outgoing = message(strong, item);
        const auto voice = document && document->isVoiceMessage();
        const auto round = document && document->isVideoMessage();
        const auto duration = document ? document->duration() : 0;
        const auto video = document && (document->isVideoFile() || document->isGifv());
        auto list = Ui::PreparedList();
        auto photos = false;
        for (size_t i = 0; i != batch.size(); ++i) {
            const auto source = strong->data().message(batch[i]);
            const auto media = source ? source->media() : nullptr;
            if (!media || paths[i].isEmpty()) { finish(); return; }
            auto file = Ui::PreparedFile(paths[i]);
            if (const auto data = media->document()) file.displayName = TriangleGramSync::documentFileName(data);
            if (media->photo()) photos = true;
            list.files.push_back(std::move(file));
        }
        notify(State::Preparing);
        const auto weak = weak_from_this();
        const auto previewSize = st::sendMediaPreviewSize;
        const auto photoLimit = PhotoSideLimit();
        const auto stamp = generation;
        crl::async([weak, list = std::move(list), photos, video, voice, round, duration, caption = outgoing.textWithTags,
                previewSize, photoLimit, stamp]() mutable {
            auto voiceData = QByteArray();
            if (voice || round) {
                auto file = QFile(list.files.front().path);
                constexpr auto limit = 256 * 1024 * 1024;
                if (file.open(QIODevice::ReadOnly) && file.size() <= limit) voiceData = file.read(limit + 1);
                if (voiceData.size() > limit) voiceData.clear();
            } else {
                for (auto &file : list.files) Storage::PrepareDetails(file, previewSize, photoLimit);
            }
            crl::on_main([weak, list = std::move(list), photos, video, voice, round, duration, caption = std::move(caption),
                    voiceData = std::move(voiceData), stamp]() mutable {
                const auto self = weak.lock();
                if (!self || !self->alive || self->generation != stamp) return;
                const auto session = self->session.get();
                if (!session) { self->finish(); return; }
                const auto outgoing = self->action(session);
                if (voice || round) {
                    if (voiceData.isEmpty()) { self->finish(); return; }
                    self->beginWait(1);
                    const auto phase = self->generation;
                    session->api().fileLoader()->addTask(std::make_unique<FileLoadTask>(FileLoadTask::VoiceArgs{
                        .session = session, .voice = std::move(voiceData), .duration = duration, .video = round,
                        .to = FileLoadTo(self->peer, outgoing.options, outgoing.replyTo, MsgId()), .caption = std::move(caption),
                        .localIdAssigned = [weak, phase](FullMsgId id) {
                            if (const auto self = weak.lock(); self && self->alive && self->generation == phase) self->assignedId(id);
                        },
                        .sendAllowed = [weak, phase] {
                            const auto self = weak.lock();
                            return self && self->alive && self->generation == phase;
                        },
                    }));
                    return;
                }
                auto way = Ui::SendFilesWay();
                way.setGroupFiles(true);
                way.setSendImagesAsPhotos(photos);
                auto groups = Ui::DivideByGroups(std::move(list), way, outgoing.history->peer->slowmodeApplied());
                const auto bundle = Ui::PrepareFilesBundle(std::move(groups), way, false);
                auto count = 0;
                for (const auto &group : bundle->groups) count += int(group.list.files.size());
                if (!count) { self->finish(); return; }
                self->beginWait(count);
                const auto phase = self->generation;
                for (auto &group : bundle->groups) {
                    if (!group.list.files.empty()) group.list.files.front().caption = std::move(caption);
                    auto album = group.list.files.size() > 1 ? std::make_shared<SendingAlbum>() : nullptr;
                    if (album) album->groupId = base::RandomValue<uint64>();
                    session->api().sendFiles(std::move(group.list), (photos || video) ? SendMediaType::Photo : SendMediaType::File,
                        std::move(album), outgoing, [weak, phase](FullMsgId id) {
                            if (const auto self = weak.lock(); self && self->alive && self->generation == phase) self->assignedId(id);
                        }, [weak, phase] {
                            const auto self = weak.lock();
                            return self && self->alive && self->generation == phase;
                        });
                }
            });
        });
    }
};

void Start(not_null<Main::Session*> session, const Api::SendAction &action,
        const Data::ResolvedForwardDraft &draft, bool forceCustom) {
    if (draft.items.empty()) return;
    const auto peer = action.history->peer->id;
    if (const auto i = Jobs.find({session.get(), peer}); i != Jobs.end()) i->second->finish();
    const auto job = std::make_shared<ForwardJob>();
    job->session = session;
    job->identity = session.get();
    job->peer = peer;
    job->options = action.options;
    job->sendAs = action.options.sendAs ? action.options.sendAs->id : PeerId();
    job->options.sendAs = nullptr;
    job->replyTo = action.replyTo;
    job->clearDraft = action.clearDraft;
    job->generateLocal = action.generateLocal;
    job->forwardOptions = draft.options;
    job->totalMessages = int(draft.items.size());
    for (const auto item : draft.items) {
        const auto custom = forceCustom || isTriForwardNeeded(item) || isFullTriForwardNeeded(item);
        if (job->chunks.empty() || job->chunks.back().custom != custom) job->chunks.push_back({custom, {}});
        job->chunks.back().ids.push_back(item->fullId());
    }
    Jobs[{session.get(), peer}] = job;
    const auto weak = job->weak_from_this();
    QObject::connect(&job->timeout, &QTimer::timeout, &job->timeout, [weak] {
        if (const auto self = weak.lock()) self->finish();
    });
    action.history->setForwardDraft(action.replyTo.topicRootId, action.replyTo.monoforumPeerId, {});
    job->advance();
}

}

bool isForwarding(const PeerId &id, const Main::Session &session) {
    const auto i = Jobs.find({&session, id});
    return i != Jobs.end() && i->second->alive;
}

void cancelForward(const PeerId &id, const Main::Session &session) {
    if (const auto i = Jobs.find({&session, id}); i != Jobs.end()) i->second->finish();
}

void cancelAll(const Main::Session &session) {
    auto jobs = std::vector<std::shared_ptr<ForwardJob>>();
    for (const auto &[key, job] : Jobs) if (key.first == &session) jobs.push_back(job);
    for (const auto &job : jobs) job->finish();
    for (auto i = Jobs.begin(); i != Jobs.end();) {
        if (i->first.first == &session) i = Jobs.erase(i);
        else ++i;
    }
    CancelOperations(session);
}

std::pair<QString, QString> stateName(const PeerId &id, const Main::Session &session) {
    const auto i = Jobs.find({&session, id});
    if (i == Jobs.end()) return {};
    const auto &job = *i->second;
    const auto progress = tr::tri_ForwardStatusSentCount(tr::now,
        lt_count1, QString::number(job.sentMessages), lt_count2, QString::number(job.totalMessages));
    if (job.state == ForwardJob::State::Downloading) return {tr::tri_ForwardStatusLoadingMedia(tr::now), {}};
    if (job.state == ForwardJob::State::Preparing) return {tr::tri_ForwardStatusPreparing(tr::now), progress};
    if (job.state == ForwardJob::State::Finished) return {tr::tri_ForwardStatusFinished(tr::now), progress};
    return {tr::tri_ForwardStatusForwarding(tr::now), progress};
}

bool isTriForwardNeeded(const std::vector<not_null<HistoryItem*>> &items) {
    return std::ranges::any_of(items, [](const auto item) { return isTriForwardNeeded(item); });
}

bool isTriForwardNeeded(not_null<HistoryItem*> item) {
    return item->isDeleted() || item->isTriNoForwards() || (item->media() && item->media()->ttlSeconds());
}

bool isFullTriForwardNeeded(not_null<HistoryItem*> item) {
    return item->from()->isTriNoForwards() || item->history()->peer->isTriNoForwards();
}

void intelligentForward(not_null<Main::Session*> session, const Api::SendAction &action, const Data::ResolvedForwardDraft &draft) {
    Start(session, action, draft, false);
}

void forwardMessages(not_null<Main::Session*> session, const Api::SendAction &action, bool, const Data::ResolvedForwardDraft &draft) {
    Start(session, action, draft, true);
}

}
