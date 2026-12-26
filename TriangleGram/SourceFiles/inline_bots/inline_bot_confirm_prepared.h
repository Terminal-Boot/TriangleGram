#pragma once

namespace Data {
class Thread;
}

namespace Main {
class Session;
}

namespace Ui {
class GenericBox;
}

namespace InlineBots {

void PreparedPreviewBox(
	not_null<Ui::GenericBox*> box,
	not_null<HistoryItem*> item,
	rpl::producer<not_null<Data::Thread*>> recipient,
	Fn<void()> choose,
	Fn<void(not_null<Data::Thread*>)> sent);

}
