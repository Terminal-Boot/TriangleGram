#pragma once

#include <QtCore/QString>

class QByteArray;

namespace codegen {
namespace common {

class ConstUtf8String;

class CheckedUtf8String {
public:
	CheckedUtf8String(const CheckedUtf8String &other) = default;
	CheckedUtf8String &operator=(const CheckedUtf8String &other) = default;

	explicit CheckedUtf8String(const char *string, int size = -1);
	explicit CheckedUtf8String(const QByteArray &string);
	explicit CheckedUtf8String(const ConstUtf8String &string);

	bool isValid() const {
		return valid_;
	}
	const QString &toString() const {
		return string_;
	}

private:
	QString string_;
	bool valid_ = true;

};

}
}
