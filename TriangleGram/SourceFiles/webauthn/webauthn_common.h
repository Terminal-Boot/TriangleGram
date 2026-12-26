#pragma once

#include "platform/platform_webauthn.h"

namespace Platform::WebAuthn {

void RegisterViaCable(
	const Data::Passkey::RegisterData &data,
	Fn<void(RegisterResult)> callback);
void LoginViaCable(
	const Data::Passkey::LoginData &data,
	Fn<void(LoginResult)> callback);

void RegisterViaLibfido2(
	const Data::Passkey::RegisterData &data,
	Fn<void(RegisterResult)> callback);
void LoginViaLibfido2(
	const Data::Passkey::LoginData &data,
	Fn<void(LoginResult)> callback);

[[nodiscard]] bool Libfido2DevicePresent();

[[nodiscard]] bool SecurityKeyPresent();
void RegisterViaSecurityKey(
	const Data::Passkey::RegisterData &data,
	Fn<void(RegisterResult)> callback);
void LoginViaSecurityKey(
	const Data::Passkey::LoginData &data,
	Fn<void(LoginResult)> callback);

}
