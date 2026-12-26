#pragma once

#include <QtCore/QByteArray>
#include <QtGui/QImage>

class QMimeData;
class PhotoData;

namespace HistoryView {

struct PhotoDragData {
	QImage image;
	QByteArray bytes;
};

[[nodiscard]] PhotoDragData PreparePhotoDragData(not_null<PhotoData*> photo);

void FillDragMimeWithPhoto(not_null<QMimeData*> mime, PhotoDragData &&data);

}
