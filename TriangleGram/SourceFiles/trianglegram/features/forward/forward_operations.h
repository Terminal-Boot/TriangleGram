#pragma once

#include "main/main_session.h"
#include "data/data_file_origin.h"
#include "storage/localimageloader.h"

namespace Iv { struct RichPage; }

namespace TriangleGramForward {

class Operation {
public:
    virtual ~Operation() = default;
    virtual void cancel() = 0;
};

struct UploadedMedia {
    PhotoId photo;
    DocumentId document;
};

[[nodiscard]] std::shared_ptr<Operation> LoadMedia(
    not_null<Main::Session*> session,
    DocumentId document,
    PhotoId photo,
    Data::FileOrigin origin,
    Fn<void(QString)> done);
[[nodiscard]] std::shared_ptr<Operation> UploadMedia(
    not_null<Main::Session*> session,
    PeerId peer,
    const QString &path,
    SendMediaType type,
    bool forceFile,
    const QString &displayName,
    Fn<void(UploadedMedia)> done);
[[nodiscard]] std::shared_ptr<Operation> LoadRichPage(
    not_null<Main::Session*> session,
    FullMsgId itemId,
    Fn<void(std::shared_ptr<const Iv::RichPage>)> done);
void CancelOperations(const Main::Session &session);

}
