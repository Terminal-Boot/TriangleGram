#pragma once

namespace Data {
struct AiComposeTone;
}

namespace Main {
class Session;
}

namespace Ui {
class AbstractButton;
class FlatLabel;
class GenericBox;
class InputField;
class Show;
class VerticalLayout;
}

not_null<Ui::FlatLabel*> AddAiComposeFieldDecor(
	not_null<Ui::InputField*> field,
	rpl::producer<QString> placeholder);

not_null<Ui::AbstractButton*> AddAiToneIconPreview(
	not_null<Ui::VerticalLayout*> container,
	not_null<Main::Session*> session,
	rpl::producer<DocumentId> emojiIdValue,
	Fn<void(DocumentId)> emojiIdChosen = nullptr);

void CreateAiToneBox(
	not_null<Ui::GenericBox*> box,
	not_null<Main::Session*> session,
	Fn<void(Data::AiComposeTone)> saved = nullptr);

void EditAiToneBox(
	not_null<Ui::GenericBox*> box,
	not_null<Main::Session*> session,
	const Data::AiComposeTone &tone,
	Fn<void(Data::AiComposeTone)> saved = nullptr);

void ConfirmDeleteAiTone(
	std::shared_ptr<Ui::Show> show,
	not_null<Main::Session*> session,
	const Data::AiComposeTone &tone,
	Fn<void()> done = nullptr);

void ShowAiComposeToneLimitError(
	std::shared_ptr<Ui::Show> show,
	not_null<Main::Session*> session);
