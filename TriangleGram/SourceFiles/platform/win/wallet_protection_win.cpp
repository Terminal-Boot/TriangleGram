#include "platform/win/wallet_protection_win.h"

#include "base/call_delayed.h"
#include "base/platform/win/base_windows_safe_library.h"
#include "base/platform/win/base_windows_winrt.h"
#include "base/random.h"
#include "core/update_channel.h"
#include "lang/lang_keys.h"
#include "storage/serialize_common.h"
#include "wallet/wallet_key_protection.h"
#include "wallet/wallet_vault.h"
#include "settings.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Security.Credentials.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.h>
#include <tbs.h>


namespace Platform {
namespace {

using Wallet::ProtectionError;
using namespace winrt::Windows::Security::Credentials;

using winrt::Windows::Foundation::IAsyncAction;
using winrt::Windows::Foundation::IAsyncInfo;
using winrt::Windows::Foundation::IAsyncOperation;
using AsyncStatus = winrt::Windows::Foundation::AsyncStatus;
using winrt::Windows::Storage::Streams::IBuffer;
using winrt::Windows::Security::Cryptography::CryptographicBuffer;
using winrt::Windows::UI::WindowId;

constexpr auto kPayloadVersion = quint32(1);
constexpr auto kCredentialIdSize = 16;
constexpr auto kChallengeSize = 32;
constexpr char kWrapLabel[] = "tdesktop-wallet-vault/windows-hello-wrap/v1";
constexpr auto kCredentialPrefix
	= std::wstring_view(L"TelegramDesktop.WalletVault.");
constexpr auto kPromptFocusInterval = crl::time(100);
constexpr auto kPromptFocusAttempts = 50;

TBS_RESULT(WINAPI *GetTpmDeviceInfo)(UINT32, PVOID) = nullptr;

struct WindowIdAbi {
	uint64_t value = 0;
};
HRESULT(WINAPI *GetWindowIdFromWindow)(HWND, WindowIdAbi*) = nullptr;

struct Payload {
	QByteArray credentialId;
	QByteArray challenge;
};

struct Retrieval {
	ProtectionError error = ProtectionError::Unavailable;
	KeyCredential credential = nullptr;
};

struct Signing {
	ProtectionError error = ProtectionError::Unavailable;
	Wallet::SecureBytes signature;
};

struct EnrollOperation {
	winrt::hstring name;
	QByteArray challenge;
	std::optional<WindowId> owner;
	KeyCredential credential = nullptr;
	Wallet::VaultWrap wrap;
	Fn<void(Wallet::ProtectionEnrollResult)> done;
};

struct UnwrapOperation {
	winrt::hstring name;
	QByteArray challenge;
	std::optional<WindowId> owner;
	KeyCredential credential = nullptr;
	Wallet::VaultWrap wrap;
	Fn<void(Wallet::ProtectionUnwrapResult)> done;
};

[[nodiscard]] QByteArray SerializePayload(const Payload &payload) {
	auto stream = Serialize::ByteArrayWriter(int(sizeof(quint32))
		+ Serialize::bytearraySize(payload.credentialId)
		+ Serialize::bytearraySize(payload.challenge));
	stream << kPayloadVersion << payload.credentialId << payload.challenge;
	return std::move(stream).result();
}

[[nodiscard]] std::optional<Payload> ParsePayload(const QByteArray &data) {
	auto stream = Serialize::ByteArrayReader(data);
	auto version = quint32();
	auto result = Payload();
	stream >> version >> result.credentialId >> result.challenge;
	if (!stream.ok()
		|| !stream.atEnd()
		|| version != kPayloadVersion
		|| result.credentialId.size() != kCredentialIdSize
		|| result.challenge.size() != kChallengeSize) {
		return std::nullopt;
	}
	return result;
}

[[nodiscard]] winrt::hstring CredentialName(const QByteArray &credentialId) {
	const auto hex = QString::fromLatin1(credentialId.toHex());
	return winrt::hstring(
		std::wstring(kCredentialPrefix) + hex.toStdWString());
}

[[nodiscard]] std::optional<WindowId> PromptOwner() {
	static const auto loaded = [] {
		const auto library = base::Platform::SafeLoadLibrary(
			L"Windows.UI.dll");
		return base::Platform::LoadMethod(
			library,
			"GetWindowIdFromWindow",
			GetWindowIdFromWindow);
	}();
	const auto window = QApplication::activeWindow();
	if (!loaded || !window) {
		return std::nullopt;
	}
	auto id = WindowIdAbi();
	const auto handle = reinterpret_cast<HWND>(window->winId());
	if (FAILED(GetWindowIdFromWindow(handle, &id)) || !id.value) {
		return std::nullopt;
	}
	return WindowId{ id.value };
}

void FocusUnownedPrompt(int attemptsLeft = kPromptFocusAttempts) {
	const auto window = FindWindow(L"Credential Dialog Xaml Host", nullptr);
	if (window && IsWindowVisible(window)) {
		if (GetForegroundWindow() == window || SetForegroundWindow(window)) {
			LOG(("Wallet Info: the Windows Hello prompt is in the "
				"foreground, attempts left: %1.").arg(attemptsLeft));
			return;
		}
	}
	if (attemptsLeft > 0) {
		base::call_delayed(kPromptFocusInterval, [=] {
			FocusUnownedPrompt(attemptsLeft - 1);
		});
	} else {
		LOG(("Wallet Warning: the Windows Hello prompt was not brought to "
			"the foreground, found: %1.").arg(window ? 1 : 0));
	}
}

[[nodiscard]] IAsyncOperation<KeyCredentialRetrievalResult> RequestCreate(
		const winrt::hstring &name,
		const std::optional<WindowId> &owner) {
	const auto option = KeyCredentialCreationOption::ReplaceExisting;
	if (owner) {
		auto owned = base::WinRT::Try([&] {
			return KeyCredentialManager::RequestCreateForWindowAsync(
				*owner,
				name,
				option);
		});
		if (owned) {
			return std::move(*owned);
		}
	}
	auto result = KeyCredentialManager::RequestCreateAsync(name, option);
	FocusUnownedPrompt();
	return result;
}

[[nodiscard]] IAsyncOperation<KeyCredentialOperationResult> RequestSign(
		const KeyCredential &credential,
		const IBuffer &data,
		const std::optional<WindowId> &owner) {
	if (owner) {
		if (const auto owned = credential.try_as<IKeyCredentialWithWindow>()) {
			auto request = base::WinRT::Try([&] {
				return owned.RequestSignForWindowAsync(*owner, data);
			});
			if (request) {
				return std::move(*request);
			}
		}
	}
	auto result = credential.RequestSignAsync(data);
	FocusUnownedPrompt();
	return result;
}

[[nodiscard]] QByteArray RandomBytes(int size) {
	auto result = QByteArray(size, Qt::Uninitialized);
	base::RandomFill(result.data(), result.size());
	return result;
}

[[nodiscard]] IBuffer ToBuffer(const QByteArray &bytes) {
	return CryptographicBuffer::CreateFromByteArray(
		winrt::array_view<const uint8_t>(
			reinterpret_cast<const uint8_t*>(bytes.constData()),
			uint32_t(bytes.size())));
}

[[nodiscard]] Wallet::SecureBytes TakeSecure(const IBuffer &buffer) {
	if (!buffer) {
		return Wallet::SecureBytes();
	}
	const auto data = buffer.data();
	const auto length = buffer.Length();
	if (!data || !length) {
		return Wallet::SecureBytes();
	}
	auto result = Wallet::SecureBytes(bytes::make_span(data, length));
	SecureZeroMemory(data, length);
	return result;
}

[[nodiscard]] bool UninstallerPresent() {
	static const auto Result = QFile::exists(cExeDir() + u"unins000.exe"_q);
	return Result;
}

[[nodiscard]] bool DebugPortable() {
#ifdef _DEBUG
	static const auto Result = (QDir(cWorkingDir())
		== QDir(cExeDir() + u"TelegramForcePortable"_q));
	return Result;
#else
	return false;
#endif
}

[[nodiscard]] bool ReadTpmPresence() {
	const auto library = base::Platform::SafeLoadLibrary(L"tbs.dll");
	if (!base::Platform::LoadMethod(
			library,
			"Tbsi_GetDeviceInfo",
			GetTpmDeviceInfo)) {
		return false;
	}
	auto info = TPM_DEVICE_INFO();
	const auto result = GetTpmDeviceInfo(sizeof(info), &info);
	LOG(("Wallet Info: TBS device info result %1, TPM version %2."
		).arg(result
		).arg(info.tpmVersion));
	return (result == TBS_SUCCESS) && (info.tpmVersion != 0);
}

[[nodiscard]] bool TpmPresent() {
	static const auto Result = ReadTpmPresence();
	return Result;
}

[[nodiscard]] ProtectionError Classify(KeyCredentialStatus status) {
	switch (status) {
	case KeyCredentialStatus::Success:
		return ProtectionError::None;
	case KeyCredentialStatus::NotFound:
		LOG(("Wallet Error: Windows Hello credential not found."));
		return ProtectionError::Absent;
	case KeyCredentialStatus::UserCanceled:
		return ProtectionError::Cancelled;
	case KeyCredentialStatus::SecurityDeviceLocked:
		LOG(("Wallet Info: Windows Hello is locked out, prompt dismissed."));
		return ProtectionError::Cancelled;
	}
	LOG(("Wallet Error: Windows Hello operation failed, status %1."
		).arg(int(status)));
	return ProtectionError::Unavailable;
}

[[nodiscard]] ProtectionError ClassifyFailure(
		const IAsyncInfo &info,
		AsyncStatus status) {
	const auto code = base::WinRT::Try([&] {
		return uint32(info.ErrorCode().value);
	}).value_or(0);
	LOG(("Wallet Error: Windows Hello operation ended with async status %1, "
		"code 0x%2."
		).arg(int(status)
		).arg(code, 8, 16, QChar('0')));
	return ProtectionError::Unavailable;
}

[[nodiscard]] Wallet::SecureBytes DeriveWrapKey(
		const Wallet::SecureBytes &signature,
		const QByteArray &salt) {
	return Wallet::HkdfSha256(
		signature.span(),
		bytes::make_span(salt),
		bytes::make_span(kWrapLabel, sizeof(kWrapLabel) - 1),
		Wallet::kVaultKeySize);
}

[[nodiscard]] Retrieval ReadRetrieval(
		const IAsyncOperation<KeyCredentialRetrievalResult> &that,
		AsyncStatus status) {
	if (status != AsyncStatus::Completed) {
		return { .error = ClassifyFailure(that, status) };
	}
	auto read = base::WinRT::Try([&] {
		const auto result = that.GetResults();
		auto retrieval = Retrieval{ .error = Classify(result.Status()) };
		if (retrieval.error == ProtectionError::None) {
			retrieval.credential = result.Credential();
			if (!retrieval.credential) {
				retrieval.error = ProtectionError::Unavailable;
			}
		}
		return retrieval;
	});
	return read ? std::move(*read) : Retrieval();
}

[[nodiscard]] Signing ReadSigning(
		const IAsyncOperation<KeyCredentialOperationResult> &that,
		AsyncStatus status) {
	if (status != AsyncStatus::Completed) {
		return { .error = ClassifyFailure(that, status) };
	}
	auto read = base::WinRT::Try([&] {
		const auto result = that.GetResults();
		auto signing = Signing{ .error = Classify(result.Status()) };
		if (signing.error == ProtectionError::None) {
			signing.signature = TakeSecure(result.Result());
			if (signing.signature.empty()) {
				signing.error = ProtectionError::Unavailable;
			}
		}
		return signing;
	});
	return read ? std::move(*read) : Signing();
}

void AnswerEnroll(
		Fn<void(Wallet::ProtectionEnrollResult)> done,
		ProtectionError error) {
	crl::on_main([done = std::move(done), error] {
		done({ .error = error });
	});
}

void AnswerUnwrap(
		Fn<void(Wallet::ProtectionUnwrapResult)> done,
		ProtectionError error) {
	crl::on_main([done = std::move(done), error] {
		done({ .error = error });
	});
}

class WindowsHelloProtection final : public Wallet::ProtectionProvider {
public:
	[[nodiscard]] Wallet::VaultKind kind() const override;
	[[nodiscard]] rpl::producer<bool> available() const override;
	[[nodiscard]] rpl::producer<QString> title() const override;
	[[nodiscard]] rpl::producer<QString> description() const override;
	[[nodiscard]] rpl::producer<QString> label() const override;

	void enroll(
		not_null<Storage::Account*> local,
		Fn<void(Wallet::ProtectionEnrollResult)> done) override;
	void unwrap(
		not_null<Storage::Account*> local,
		Wallet::VaultWrap wrap,
		Fn<void(Wallet::ProtectionUnwrapResult)> done) override;
	void remove(
		not_null<Storage::Account*> local,
		Wallet::VaultWrap wrap,
		Fn<void(ProtectionError)> done) override;

	void prime();

private:
	void signForEnroll(std::shared_ptr<EnrollOperation> op);
	void signForUnwrap(std::shared_ptr<UnwrapOperation> op);
	void discardCredential(const winrt::hstring &name);

	rpl::variable<bool> _available = false;
	bool _uninstaller = false;
	bool _debugPortable = false;
	bool _tpm = false;

};

Wallet::VaultKind WindowsHelloProtection::kind() const {
	return Wallet::VaultKind::WindowsHello;
}

rpl::producer<bool> WindowsHelloProtection::available() const {
	return _available.value();
}

rpl::producer<QString> WindowsHelloProtection::title() const {
	return tr::lng_settings_use_winhello();
}

rpl::producer<QString> WindowsHelloProtection::description() const {
	return tr::lng_wallet_protection_hello_about();
}

rpl::producer<QString> WindowsHelloProtection::label() const {
	return tr::lng_wallet_protection_hello_label();
}

void WindowsHelloProtection::prime() {
	_uninstaller = UninstallerPresent();
	_debugPortable = DebugPortable();
	_tpm = TpmPresent();
	const auto started = base::WinRT::Try([&] {
		KeyCredentialManager::IsSupportedAsync().Completed([this](
				IAsyncOperation<bool> that,
				AsyncStatus status) {
			const auto supported = (status == AsyncStatus::Completed)
				&& base::WinRT::Try([&] {
					return that.GetResults();
				}).value_or(false);
			crl::on_main([this, supported] {
				_available = (_uninstaller
						|| Core::BuildIsCanary
						|| _debugPortable)
					&& _tpm
					&& supported;
				LOG(("Wallet Info: Windows Hello availability: "
					"uninstaller %1, canary %2, debug portable %3, "
					"TPM %4, supported %5."
					).arg(_uninstaller ? 1 : 0
					).arg(Core::BuildIsCanary ? 1 : 0
					).arg(_debugPortable ? 1 : 0
					).arg(_tpm ? 1 : 0
					).arg(supported ? 1 : 0));
			});
		});
	});
	if (!started) {
		LOG(("Wallet Error: Windows Hello support check could not start."));
	}
}

void WindowsHelloProtection::enroll(
		not_null<Storage::Account*> local,
		Fn<void(Wallet::ProtectionEnrollResult)> done) {
	if (!_available.current()) {
		AnswerEnroll(std::move(done), ProtectionError::Unavailable);
		return;
	}
	const auto credentialId = RandomBytes(kCredentialIdSize);
	auto op = std::make_shared<EnrollOperation>();
	op->name = CredentialName(credentialId);
	op->challenge = RandomBytes(kChallengeSize);
	op->owner = PromptOwner();
	op->wrap = Wallet::VaultWrap{
		.kind = Wallet::VaultKind::WindowsHello,
		.salt = RandomBytes(Wallet::kVaultSaltSize),
		.openSecret = SerializePayload({
			.credentialId = credentialId,
			.challenge = op->challenge,
		}),
	};
	op->done = std::move(done);
	const auto started = base::WinRT::Try([&] {
		RequestCreate(op->name, op->owner).Completed([op, this](
				IAsyncOperation<KeyCredentialRetrievalResult> that,
				AsyncStatus status) {
			auto retrieval = ReadRetrieval(that, status);
			crl::on_main([op, result = std::move(retrieval), this]() mutable {
				if (result.error != ProtectionError::None) {
					if (result.error == ProtectionError::Unavailable) {
						discardCredential(op->name);
					}
					op->done({ .error = result.error });
					return;
				}
				op->credential = std::move(result.credential);
				signForEnroll(op);
			});
		});
	});
	if (!started) {
		AnswerEnroll(std::move(op->done), ProtectionError::Unavailable);
	}
}

void WindowsHelloProtection::signForEnroll(
		std::shared_ptr<EnrollOperation> op) {
	const auto started = base::WinRT::Try([&] {
		RequestSign(
			op->credential,
			ToBuffer(op->challenge),
			op->owner
		).Completed([op, this](
				IAsyncOperation<KeyCredentialOperationResult> that,
				AsyncStatus status) {
			auto signing = ReadSigning(that, status);
			crl::on_main([op, signing = std::move(signing), this]() mutable {
				if (signing.error != ProtectionError::None) {
					discardCredential(op->name);
					op->done({ .error = signing.error });
					return;
				}
				auto wrapKey = DeriveWrapKey(signing.signature, op->wrap.salt);
				signing.signature.clear();
				if (wrapKey.empty()) {
					discardCredential(op->name);
					op->done({ .error = ProtectionError::Unavailable });
					return;
				}
				op->done({
					.wrap = Wallet::VaultPreparedWrap{
						.wrap = std::move(op->wrap),
						.wrapKey = std::move(wrapKey),
					},
					.error = ProtectionError::None,
				});
			});
		});
	});
	if (!started) {
		discardCredential(op->name);
		AnswerEnroll(std::move(op->done), ProtectionError::Unavailable);
	}
}

void WindowsHelloProtection::unwrap(
		not_null<Storage::Account*> local,
		Wallet::VaultWrap wrap,
		Fn<void(Wallet::ProtectionUnwrapResult)> done) {
	auto payload = ParsePayload(wrap.openSecret);
	if (!payload) {
		AnswerUnwrap(std::move(done), ProtectionError::Corrupt);
		return;
	}
	auto op = std::make_shared<UnwrapOperation>();
	op->name = CredentialName(payload->credentialId);
	op->challenge = std::move(payload->challenge);
	op->owner = PromptOwner();
	op->wrap = std::move(wrap);
	op->done = std::move(done);
	const auto started = base::WinRT::Try([&] {
		KeyCredentialManager::OpenAsync(op->name).Completed([op, this](
				IAsyncOperation<KeyCredentialRetrievalResult> that,
				AsyncStatus status) {
			auto retrieval = ReadRetrieval(that, status);
			crl::on_main([op, result = std::move(retrieval), this]() mutable {
				if (result.error != ProtectionError::None) {
					op->done({ .error = result.error });
					return;
				}
				op->credential = std::move(result.credential);
				signForUnwrap(op);
			});
		});
	});
	if (!started) {
		AnswerUnwrap(std::move(op->done), ProtectionError::Unavailable);
	}
}

void WindowsHelloProtection::signForUnwrap(
		std::shared_ptr<UnwrapOperation> op) {
	const auto started = base::WinRT::Try([&] {
		RequestSign(
			op->credential,
			ToBuffer(op->challenge),
			op->owner
		).Completed([op](
				IAsyncOperation<KeyCredentialOperationResult> that,
				AsyncStatus status) {
			auto signing = ReadSigning(that, status);
			crl::on_main([op, signing = std::move(signing)]() mutable {
				if (signing.error != ProtectionError::None) {
					op->done({ .error = signing.error });
					return;
				}
				const auto wrapKey = DeriveWrapKey(
					signing.signature,
					op->wrap.salt);
				signing.signature.clear();
				if (wrapKey.empty()) {
					op->done({ .error = ProtectionError::Unavailable });
					return;
				}
				auto key = Wallet::UnwrapVaultKey(op->wrap, wrapKey);
				if (!key) {
					op->done({ .error = ProtectionError::Corrupt });
					return;
				}
				op->done({
					.key = std::move(key),
					.error = ProtectionError::None,
				});
			});
		});
	});
	if (!started) {
		AnswerUnwrap(std::move(op->done), ProtectionError::Unavailable);
	}
}

void WindowsHelloProtection::remove(
		not_null<Storage::Account*> local,
		Wallet::VaultWrap wrap,
		Fn<void(ProtectionError)> done) {
	if (const auto payload = ParsePayload(wrap.openSecret)) {
		discardCredential(CredentialName(payload->credentialId));
	}
	crl::on_main([done = std::move(done)] {
		done(ProtectionError::None);
	});
}

void WindowsHelloProtection::discardCredential(const winrt::hstring &name) {
	base::WinRT::Try([&] {
		KeyCredentialManager::DeleteAsync(name).Completed([](
				IAsyncAction,
				AsyncStatus status) {
			if (status != AsyncStatus::Completed) {
				LOG(("Wallet Warning: Windows Hello credential deletion "
					"ended with async status %1.").arg(int(status)));
			}
		});
	});
}

}

void RegisterWalletProtectionProvider() {
	auto provider = std::make_unique<WindowsHelloProtection>();
	const auto raw = provider.get();
	Wallet::RegisterProtectionProvider(std::move(provider));
	if (Wallet::ProtectionProviderFor(Wallet::VaultKind::WindowsHello) == raw) {
		raw->prime();
	}
}

}
