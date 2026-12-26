#include "ui/widgets/fields/password_input.h"

namespace Ui {

PasswordInput::PasswordInput(
	QWidget *parent,
	const style::InputField &st,
	rpl::producer<QString> placeholder,
	const QString &val)
: MaskedInputField(parent, st, std::move(placeholder), val) {
	QLineEdit::setEchoMode(QLineEdit::Password);
}

}
