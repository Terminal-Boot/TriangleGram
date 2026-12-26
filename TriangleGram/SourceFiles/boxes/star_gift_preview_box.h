#pragma once

namespace Data {
struct StarGift;
struct UniqueGift;
struct UniqueGiftAttributes;
enum class GiftAttributeIdType;
}

namespace Window {
class SessionController;
}

namespace Ui {

class GenericBox;

void StarGiftPreviewBox(
	not_null<GenericBox*> box,
	const QString &title,
	Data::UniqueGiftAttributes attributes,
	Data::GiftAttributeIdType tab,
	std::shared_ptr<Data::UniqueGift> selected);

[[nodiscard]] QImage GenerateGiftCardBackground(QSize single, QMargins extend);
void PaintGiftCardBackground(QPainter &p, const QImage &background, QRect rect);

}
