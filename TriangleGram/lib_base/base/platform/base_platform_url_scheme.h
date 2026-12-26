#pragma once

namespace base::Platform {

struct UrlSchemeDescriptor {
	QString executable;
	QString arguments;
	QString protocol;
	QString protocolName;
	QString shortAppName;
	QString longAppName;
	QString displayAppName;
	QString displayAppDescription;
};

[[nodiscard]] bool CheckUrlScheme(const UrlSchemeDescriptor &descriptor);
void RegisterUrlScheme(const UrlSchemeDescriptor &descriptor);
void UnregisterUrlScheme(const UrlSchemeDescriptor &descriptor);

}
