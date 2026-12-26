#pragma once

#include "stripe/stripe_address.h"

#include <QtCore/QString>

namespace Stripe {

struct PaymentConfiguration {
	QString publishableKey;

	//	= BillingAddressFields::None;

	QString companyName;
};

}
