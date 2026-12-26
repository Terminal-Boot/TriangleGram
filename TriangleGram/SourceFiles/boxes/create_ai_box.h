#pragma once

#include "base/object_ptr.h"

namespace Main {
class Session;
}

namespace Ui {
class GenericBox;
}

namespace ChatHelpers {
class Show;
}

namespace Iv {
struct RichPage;
}

namespace Iv::Editor {

struct CreateAiBoxArgs {
	not_null<Main::Session*> session;
	Fn<void(std::shared_ptr<const RichPage>)> applyToPage;
};

void CreateAiBox(not_null<Ui::GenericBox*> box, CreateAiBoxArgs &&args);
void ShowCreateAiBox(
	std::shared_ptr<ChatHelpers::Show> show,
	CreateAiBoxArgs &&args);

}
