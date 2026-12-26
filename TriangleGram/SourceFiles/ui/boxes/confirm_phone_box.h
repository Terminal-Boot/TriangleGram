#pragma once

#include "ui/layers/box_content.h"
#include "ui/widgets/sent_code_field.h"

namespace Ui {

class FlatLabel;
class RoundButton;

class ConfirmPhoneBox final : public Ui::BoxContent {
public:
	ConfirmPhoneBox(
		QWidget*,
		const QString &phone,
		int codeLength,
		const QString &openUrl,
		std::optional<int> timeout);

	[[nodiscard]] rpl::producer<QString> checkRequests() const;
	[[nodiscard]] rpl::producer<> resendRequests() const;

	void callDone();
	void showServerError(const QString &text);

protected:
	void prepare() override;
	void setInnerFocus() override;

	void paintEvent(QPaintEvent *e) override;
	void resizeEvent(QResizeEvent *e) override;

private:
	void sendCode();
	void sendCall();

	[[nodiscard]] int fragmentSkip() const;

	void showError(const QString &error);

	const QString _phone;

	const int _sentCodeLength = 0;

	bool _isWaitingCheck = false;

	object_ptr<Ui::FlatLabel> _about = { nullptr };
	object_ptr<Ui::SentCodeField> _code = { nullptr };
	object_ptr<Ui::RoundButton> _fragment = { nullptr };

	QString _error;
	Ui::SentCodeCall _call;

	rpl::event_stream<QString> _checkRequests;
	rpl::event_stream<> _resendRequests;

};

}
