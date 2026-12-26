#pragma once

#include "ui/widgets/fields/masked_input_field.h"

namespace style {
struct InputField;
}

namespace Ui {

class PasswordInput final : public MaskedInputField {
public:
	PasswordInput(
		QWidget *parent,
		const style::InputField &st,
		rpl::producer<QString> placeholder = nullptr,
		const QString &val = QString());

};

}
