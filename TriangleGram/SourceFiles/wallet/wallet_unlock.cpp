#include "wallet/wallet_unlock.h"

#include "base/openssl_help.h"
#include "base/weak_qptr.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_user.h"
#include "info/channel_statistics/boosts/giveaway/boost_badge.h"
#include "lang/lang_keys.h"
#include "lottie/lottie_icon.h"
#include "main/session/session_show.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "settings/settings_common.h"
#include "storage/storage_domain.h"
#include "ui/boxes/confirm_box.h"
#include "ui/controls/button_busy.h"
#include "ui/layers/generic_box.h"
#include "ui/toast/toast.h"
#include "ui/vertical_list.h"
#include "ui/wrap/padding_wrap.h"
#include "ui/widgets/fields/password_input.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "wallet/wallet_key_protection.h"
#include "wallet/wallet_session.h"

#include "styles/style_boxes.h"
#include "styles/style_giveaway.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_wallet.h"

namespace Wallet {
namespace {

constexpr auto kRetainedToastDuration = 4 * crl::time(1000);
constexpr auto kProblemToastDuration = 8 * crl::time(1000);

[[nodiscard]] VaultAuthorization Share(VaultGrant grant) {
	return grant.valid()
		? std::make_shared<VaultGrant>(std::move(grant))
		: nullptr;
}

[[nodiscard]] bool OpensWithoutPresence(const VaultRuntime &vault) {
	const auto reading = vault.reading();
	return (reading.state == KeyringReading::State::Read)
		&& (reading.keyring.wrap.kind == VaultKind::Open);
}

[[nodiscard]] QString CurrentValue(rpl::producer<QString> producer) {
	auto result = QString();
	auto lifetime = rpl::lifetime();
	std::move(producer) | rpl::take(1) | rpl::on_next([&](QString &&value) {
		result = std::move(value);
	}, lifetime);
	return result;
}

struct HardwareUnlockArgs {
	std::shared_ptr<Main::SessionShow> show;
	not_null<ProtectionProvider*> provider;
	VaultWrap wrap;
	Fn<void(VaultAuthorization)> done;
};

void ShowRetainedToast(
		std::shared_ptr<Main::SessionShow> show,
		not_null<ProtectionProvider*> provider) {
	using WeakToast = base::weak_ptr<Ui::Toast::Instance>;
	const auto toast = std::make_shared<WeakToast>();
	const auto weakSession = base::make_weak(&show->session());
	*toast = show->showToast({
		.text = tr::lng_wallet_protection_retained(
			tr::now,
			lt_provider,
			tr::marked(CurrentValue(provider->label())),
			lt_link,
			tr::link(tr::lng_wallet_protection_retained_ask(tr::now)),
			tr::marked),
		.filter = [=](const ClickHandlerPtr &, Qt::MouseButton button) {
			if (button != Qt::LeftButton) {
				return false;
			} else if (const auto session = weakSession.get()) {
				session->wallet().vault().endRetention();
			}
			if (const auto strong = toast->get()) {
				strong->hideAnimated();
			}
			return true;
		},
		.duration = kRetainedToastDuration,
	});
}

void HardwareUnlockBox(
		not_null<Ui::GenericBox*> box,
		HardwareUnlockArgs args) {
	struct State {
		rpl::variable<bool> asking = true;
		Fn<void()> ask;
		bool reported = false;
		bool busy = false;
	};
	const auto state = box->lifetime().make_state<State>();
	const auto show = args.show;
	const auto provider = args.provider;
	const auto done = args.done;
	const auto weak = base::make_weak(box);
	const auto weakSession = base::make_weak(&show->session());
	const auto retry = [=] { state->ask(); };
	SetupSystemPromptBox(box, provider, state->asking.value(), retry);
	const auto remember = (provider->kind() == VaultKind::WindowsHello)
		? nullptr
		: box->addRow(
			object_ptr<Ui::Checkbox>(
				box,
				tr::lng_wallet_passcode_remember(tr::now),
				true,
				st::defaultBoxCheckbox),
			st::walletPasscodeCheckboxMargin);
	Ui::AddSkip(box->verticalLayout());
	const auto report = [=](VaultAuthorization grant) {
		state->reported = true;
		box->closeBox();
		done(std::move(grant));
	};
	const auto toast = [=](tr::phrase<lngtag_provider> phrase) {
		show->showToast(
			phrase(tr::now, lt_provider, CurrentValue(provider->label())),
			kProblemToastDuration);
	};
	const auto answered = [=](quint32 epoch, ProtectionUnwrapResult result) {
		if (!weak || !weakSession || !show->valid() || state->reported) {
			return;
		}
		state->busy = false;
		state->asking = false;
		auto &session = show->session();
		auto &vault = session.wallet().vault();
		if (vault.clearEpoch() != epoch
			|| session.account().maybeSession() != &session
			|| !CurrentVaultWrap(vault, args.wrap)) {
			report(nullptr);
			return;
		}
		const auto error = (result.error == ProtectionError::None
			&& (!result.key || result.key->size() != kVaultKeySize))
			? ProtectionError::Corrupt
			: result.error;
		switch (error) {
		case ProtectionError::Cancelled:
			return;
		case ProtectionError::AuthenticationFailed:
			toast(tr::lng_wallet_protection_hardware_failed);
			return;
		case ProtectionError::Unavailable:
		case ProtectionError::Corrupt:
			session.wallet().setVaultKeyUnusable(true);
			toast(tr::lng_wallet_protection_hardware_unavailable);
			report(nullptr);
			return;
		case ProtectionError::Absent:
			session.wallet().setVaultKeyUnusable(true);
			toast(tr::lng_wallet_protection_hardware_absent);
			report(nullptr);
			return;
		case ProtectionError::None:
			break;
		}
		if (!vault.unlockWith(std::move(*result.key), epoch)) {
			show->showToast(tr::lng_wallet_vault_unavailable(tr::now));
			report(nullptr);
			return;
		}
		session.wallet().setVaultKeyUnusable(false);
		vault.setRetention(!remember || remember->checked());
		report(Share(vault.grant(session.uniqueId())));
		if (!remember && show->valid()) {
			ShowRetainedToast(show, provider);
		}
	};
	state->ask = [=] {
		if (state->busy || !weakSession || !show->valid()) {
			return;
		}
		auto &session = show->session();
		if (!CurrentVaultWrap(session.wallet().vault(), args.wrap)) {
			report(nullptr);
			return;
		}
		const auto epoch = session.wallet().vault().clearEpoch();
		state->busy = true;
		state->asking = true;
		provider->unwrap(&session.local(), args.wrap, [=](
				ProtectionUnwrapResult result) {
			answered(epoch, std::move(result));
		});
	};
	box->showFinishes() | rpl::take(1) | rpl::on_next([=] {
		state->ask();
	}, box->lifetime());
	box->boxClosing() | rpl::on_next([=] {
		if (!state->reported) {
			state->reported = true;
			done(nullptr);
		}
	}, box->lifetime());
}

void UnlockWithProvider(
		std::shared_ptr<Main::SessionShow> show,
		not_null<ProtectionProvider*> provider,
		VaultWrap wrap,
		Fn<void(VaultAuthorization)> done) {
	if (!show->valid()) {
		done(nullptr);
		return;
	}
	show->showBox(Box(HardwareUnlockBox, HardwareUnlockArgs{
		.show = show,
		.provider = provider,
		.wrap = std::move(wrap),
		.done = std::move(done),
	}));
}

void UnlockByKind(
		std::shared_ptr<Main::SessionShow> show,
		KeyringReading reading,
		Fn<void(VaultAuthorization)> done) {
	auto &session = show->session();
	auto &vault = session.wallet().vault();
	const auto wrap = &reading.keyring.wrap;
	const auto unavailable = [show, done] {
		show->showToast(tr::lng_wallet_vault_unavailable(tr::now));
		done(nullptr);
	};
	if (vault.retained()) {
		done(Share(vault.grant(session.uniqueId())));
		return;
	}
	if (quint32(wrap->kind) >= kFirstReservedVaultKind) {
		const auto provider = ProtectionProviderFor(wrap->kind);
		if (!provider) {
			session.wallet().setVaultKeyUnusable(true);
			unavailable();
			return;
		}
		UnlockWithProvider(show, provider, *wrap, done);
	} else if (wrap->kind == VaultKind::Open) {
		if (vault.unlockOpen()) {
			done(Share(vault.grant(session.uniqueId())));
		} else {
			unavailable();
		}
	} else {
		if (!show->valid()) {
			done(nullptr);
			return;
		}
		show->showBox(Box(WalletPasscodeBox, WalletPasscodeBoxArgs{
			.show = show,
			.check = WalletPasscodeCheck::Vault,
			.passed = [done](WalletPasscodeGate gate) {
				done(Share(std::move(gate.grant)));
			},
			.cancelled = [done] { done(nullptr); },
		}));
	}
}

}

bool VaultUnlockSilent(not_null<Main::Session*> session) {
	const auto &vault = session->wallet().vault();
	return vault.retained() || OpensWithoutPresence(vault);
}

VaultAuthorization AcquireSilentVaultUnlock(
		not_null<Main::Session*> session) {
	auto &vault = session->wallet().vault();
	if (vault.retained()
		|| (OpensWithoutPresence(vault) && vault.unlockOpen())) {
		return Share(vault.grant(session->uniqueId()));
	}
	return nullptr;
}

namespace {

[[nodiscard]] std::optional<VaultWrap> CommittedPasscodeWrap(
		VaultRuntime &vault) {
	const auto reading = vault.reading();
	if (reading.state != KeyringReading::State::Read
		|| reading.keyring.wrap.kind != VaultKind::Passcode) {
		return std::nullopt;
	}
	return reading.keyring.wrap;
}

struct GateDerivation {
	WalletPasscodeCheck check = WalletPasscodeCheck::Vault;
	std::optional<Storage::PasscodeDerivation> keyData;
	std::optional<VaultWrap> vaultWrap;
	SecureBytes passcode;
	std::optional<SecureBytes> vaultKey;

	void run();
};

void GateDerivation::run() {
	auto utf8 = QByteArray(
		reinterpret_cast<const char*>(passcode.span().data()),
		passcode.size());
	const auto cleanse = gsl::finally([&] {
		if (!utf8.isEmpty()) {
			OPENSSL_cleanse(utf8.data(), utf8.size());
		}
		if (check == WalletPasscodeCheck::Vault) {
			passcode.clear();
		}
	});
	if (vaultWrap) {
		if (const auto wrapKey = DeriveVaultWrapKey(*vaultWrap, utf8)) {
			vaultKey = UnwrapVaultKey(*vaultWrap, *wrapKey);
		}
	}
	if (keyData) {
		keyData->run();
	}
}

[[nodiscard]] QString ForgottenPasscodeAbout() {
	auto result = tr::lng_wallet_passcode_forgot_about(tr::now);
	for (const auto &[index, account] : Core::App().domain().accounts()) {
		if (!account->sessionExists()) {
			continue;
		}
		const auto loss = WalletLossOnLogout(account.get());
		auto paragraph = WalletLossWarning(loss);
		if (paragraph.isEmpty()) {
			if (!loss.holdsRecords) {
				continue;
			}
			paragraph = tr::lng_wallet_passcode_forgot_backed(tr::now);
		}
		const auto session = account->maybeSession();
		result += u"\n\n"_q
			+ (session
				? (session->user()->name() + u": "_q + paragraph)
				: paragraph);
	}
	return result;
}

void DropForgottenPasscode(std::shared_ptr<Main::SessionShow> show) {
	if (!show->valid()) {
		return;
	}
	show->session().wallet().resetCustodyAfterForgottenPasscode([show](
			CustodyResetResult result) {
		if (result == CustodyResetResult::Refused || !show->valid()) {
			return;
		} else if (result == CustodyResetResult::Failed) {
			show->showToast(tr::lng_wallet_passcode_forgot_failed(tr::now));
			return;
		}
		show->showToast(tr::lng_wallet_passcode_forgot_done(tr::now));
	});
}

void ConfirmForgottenPasscode(
		std::shared_ptr<Main::SessionShow> show,
		Fn<void()> closeGate) {
	show->showBox(Ui::MakeConfirmBox({
		.text = ForgottenPasscodeAbout(),
		.confirmed = [=](Fn<void()> &&close) {
			close();
			if (Core::App().domain().local().appLockEnabled()) {
				LOG(("Wallet Warning: a forgotten-passcode reset was "
					"confirmed after the app lock was enabled; nothing "
					"removed."));
				return;
			}
			DropForgottenPasscode(show);
			closeGate();
		},
		.confirmText = tr::lng_wallet_passcode_forgot_confirm(),
		.confirmStyle = &st::attentionBoxButton,
		.title = tr::lng_wallet_passcode_forgot(),
	}));
}

}

bool KeyAuthorization::valid() const {
	return (grant != nullptr) || (install != nullptr);
}

void AcquireVaultUnlock(VaultUnlockArgs args) {
	Expects(args.show != nullptr);

	using State = KeyringReading::State;
	const auto show = args.show;
	const auto mayInstall = args.mayInstall;
	const auto done = std::move(args.done);
	const auto answer = [=](KeyAuthorization result) {
		if (done) {
			done(std::move(result));
		}
	};
	if (!show->valid()) {
		answer({});
		return;
	}
	const auto weakSession = base::make_weak(&show->session());
	const auto acquired = [=](VaultAuthorization grant) {
		if (!weakSession || !show->valid() || !grant) {
			answer({});
			return;
		}
		auto result = KeyAuthorization{ .grant = std::move(grant) };
		if (mayInstall) {
			result.install = MakeCustodyInstaller(show, result.grant);
		}
		answer(std::move(result));
	};
	auto &session = show->session();
	auto &vault = session.wallet().vault();
	auto reading = vault.reading();
	if (mayInstall && (!vault.hasLiveEntries() || vault.unusable())) {
		answer(KeyAuthorization{ .install = MakeCustodyInstaller(show) });
		return;
	}
	switch (reading.state) {
	case State::Read:
		UnlockByKind(show, std::move(reading), acquired);
		return;
	case State::Absent:
		if (mayInstall) {
			answer(KeyAuthorization{
				.install = MakeCustodyInstaller(show),
			});
		} else {
			show->showToast(tr::lng_wallet_vault_locked(tr::now));
			answer({});
		}
		return;
	case State::Broken:
	case State::Unsupported:
		show->showToast(tr::lng_wallet_vault_unavailable(tr::now));
		answer({});
		return;
	}
	Unexpected("Vault reading state in AcquireVaultUnlock.");
}

CustodyInstaller MakeCustodyInstaller(
		std::shared_ptr<Main::SessionShow> show,
		VaultAuthorization authorization) {
	Expects(show != nullptr);

	const auto weakSession = base::make_weak(&show->session());
	return [show, weakSession, authorization](CustodyInstallRequest request) {
		struct State {
			Fn<void(CustodyInstall)> ready;
			std::optional<CustodyInstall> pending;
			bool resetting = false;
		};
		const auto state = std::make_shared<State>();
		state->ready = std::move(request.ready);
		const auto answer = [state](CustodyInstall install) {
			if (state->resetting) {
				state->pending = std::move(install);
			} else if (auto ready = base::take(state->ready)) {
				ready(std::move(install));
			}
		};
		if (!weakSession || !show->valid()) {
			answer({});
			return;
		}
		auto &vault = weakSession->wallet().vault();
		auto reading = vault.reading();
		const auto live = reading.state == KeyringReading::State::Read
			&& vault.hasLiveEntries(reading.keyring);
		const auto install = [=](
				Fn<void(std::optional<quint32>, Fn<void(bool)>)> reset) {
			ShowKeyProtectionBox(show, {
				.mode = KeyProtectionMode::Install,
				.passcodeCreated = request.passcodeCreated,
				.resetUnusableVault = std::move(reset),
				.done = [answer](KeyProtectionResult result) {
					answer({
						.grant = (!result.cancelled && !result.failed)
							? Share(std::move(result.grant))
							: nullptr,
						.passcodeCreatedFromEpoch = result.passcodeCreatedFromEpoch,
					});
				},
			});
		};
		if (!live) {
			install(nullptr);
		} else if (vault.unusable()) {
			const auto reset = request.resetUnusableVault;
			if (!reset) {
				answer({});
				return;
			}
			install([=](
					std::optional<quint32> createdFromEpoch,
					Fn<void(bool)> done) {
				state->resetting = true;
				reset(createdFromEpoch, [=](CustodyResetResult result) {
					if (result == CustodyResetResult::Failed
						&& weakSession && show->valid()) {
						show->showToast(
							tr::lng_wallet_passcode_forgot_failed(tr::now));
					}
					done(result == CustodyResetResult::Done);
					state->resetting = false;
					if (auto pending = base::take(state->pending)) {
						answer(std::move(*pending));
					}
				});
			});
		} else if (reading.keyring.wrap.kind == VaultKind::Open) {
			install(nullptr);
		} else if (authorization && authorization->valid()) {
			answer({ .grant = authorization });
		} else {
			UnlockByKind(show, std::move(reading), [answer](
					VaultAuthorization grant) {
				answer({ .grant = std::move(grant) });
			});
		}
	};
}

void DropUnusedPasscode() {
	auto &local = Core::App().domain().local();
	if (!local.hasPasscode()
		|| local.appLockEnabled()
		|| LiveKeyProtection() == VaultKind::Passcode) {
		return;
	}
	local.clearPasscodeAfterReset();
	if (local.hasPasscode()) {
		LOG(("Wallet Error: could not remove the passcode after its last "
			"dependent went; the next reconciliation tries again."));
		return;
	}
	Core::App().settings().setSystemUnlockEnabled(false);
	Core::App().saveSettingsDelayed();
	Core::App().localPasscodeChanged();
}

void WalletPasscodeBox(
		not_null<Ui::GenericBox*> box,
		WalletPasscodeBoxArgs args) {
	Expects(args.passed != nullptr);

	struct State {
		bool reported = false;
		bool busy = false;
		QPointer<Ui::RoundButton> submit;
	};
	const auto state = box->lifetime().make_state<State>();
	const auto weakSession = base::make_weak(&args.show->session());
	box->setStyle(st::walletPillBox);
	box->setNoContentMargin(true);
	box->addTopButton(st::boxTitleClose, [=] { box->closeBox(); });

	auto icon = Settings::CreateLottieIcon(
		box->verticalLayout(),
		{
			.name = u"local_passcode_enter"_q,
			.sizeOverride = st::normalBoxLottieSize,
		},
		st::walletPasscodeLottieMargin);
	box->verticalLayout()->add(std::move(icon.widget));
	box->showFinishes() | rpl::on_next([animate = std::move(icon.animate)] {
		animate(anim::repeat::once);
	}, box->lifetime());
	box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			tr::lng_passcode_check_title(),
			st::walletPhraseTitleLabel),
		st::boxRowPadding,
		style::al_top);

	const auto &fieldSt = st::settingLocalPasscodeInputField;
	const auto wrap = box->addRow(
		object_ptr<Ui::RpWidget>(box),
		st::walletPasscodeFieldMargin);
	wrap->resize(wrap->width(), fieldSt.heightMin);
	const auto field = Ui::CreateChild<Ui::PasswordInput>(
		wrap,
		fieldSt,
		tr::lng_passcode_enter());
	wrap->widthValue(
	) | rpl::on_next([=](int width) {
		field->resize(width, field->height());
		field->moveToLeft(0, 0);
	}, wrap->lifetime());
	const auto error = box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			QString(),
			st::settingLocalPasscodeError),
		st::walletPasscodeErrorMargin,
		style::al_top);
	error->hide();
	const auto forgot = (args.check == WalletPasscodeCheck::Vault
		&& !args.show->session().domain().local().appLockEnabled())
		? box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				tr::lng_wallet_passcode_forgot(tr::link),
				st::defaultFlatLabel),
			st::walletPasscodeForgotMargin,
			style::al_top)
		: nullptr;
	if (forgot) {
		const auto weak = base::make_weak(box);
		forgot->overrideLinkClickHandler([show = args.show, weak] {
			ConfirmForgottenPasscode(show, [weak] {
				if (weak) {
					weak->closeBox();
				}
			});
		});
	}
	const auto retain = (args.check != WalletPasscodeCheck::KeyData);
	const auto remember = retain
		? box->addRow(
			object_ptr<Ui::Checkbox>(
				box,
				tr::lng_wallet_passcode_remember(tr::now),
				true,
				st::defaultBoxCheckbox),
			st::walletPasscodeCheckboxMargin)
		: nullptr;
	if (remember) {
		Ui::AddSkip(box->verticalLayout());
	}
	QObject::connect(field, &Ui::MaskedInputField::changed, [=] {
		error->hide();
	});
	box->setFocusCallback([=] {
		field->setFocusFast();
	});
	const auto showError = [=](const QString &text) {
		field->setFocus();
		field->showError();
		error->show();
		error->setText(text);
	};
	const auto setBusy = [=](bool busy) {
		state->busy = busy;
		field->setDisabled(busy);
		Ui::SetButtonBusy(state->submit.data(), busy);
		if (!busy) {
			field->setFocus();
		}
	};
	const auto submit = [=] {
		if (state->busy || !weakSession || !args.show->valid()) {
			return;
		} else if (!passcodeCanTry()) {
			showError(tr::lng_flood_error(tr::now));
			return;
		}
		auto &session = args.show->session();
		auto &vault = session.wallet().vault();
		auto utf8 = field->text().toUtf8();
		const auto cleanse = gsl::finally([&] {
			if (!utf8.isEmpty()) {
				OPENSSL_cleanse(utf8.data(), utf8.size());
			}
		});
		auto job = GateDerivation{
			.check = args.check,
			.passcode = SecureBytes(utf8),
		};
		if (args.check == WalletPasscodeCheck::Vault) {
			job.vaultWrap = CommittedPasscodeWrap(vault);
		} else {
			job.keyData = session.domain().local().prepareOpen(utf8);
		}
		const auto epoch = vault.clearEpoch();
		setBusy(true);
		Storage::DeriveOnWorker(std::move(job), crl::guard(box, [=](
				GateDerivation &&job) {
			if (!weakSession || !args.show->valid() || state->reported) {
				return;
			}
			setBusy(false);
			auto &session = args.show->session();
			auto &vault = session.wallet().vault();
			auto ok = false;
			auto refused = (vault.clearEpoch() != epoch);
			switch (args.check) {
			case WalletPasscodeCheck::Vault:
				refused = refused
					|| !vault.current(session.uniqueId(), epoch)
					|| !job.vaultWrap
					|| !CurrentVaultWrap(vault, *job.vaultWrap);
				if (!refused && job.vaultKey) {
					ok = vault.unlockWith(std::move(*job.vaultKey), epoch);
					refused = !ok;
				}
				break;
			case WalletPasscodeCheck::KeyData:
				ok = !refused && job.keyData
					&& session.domain().local().checkPasscode(
						std::move(*job.keyData));
				break;
			}
			if (refused) {
				showError(tr::lng_wallet_vault_unavailable(tr::now));
				return;
			} else if (!ok) {
				cSetPasscodeBadTries(cPasscodeBadTries() + 1);
				cSetPasscodeLastTry(crl::now());
				field->selectAll();
				showError(tr::lng_passcode_wrong(tr::now));
				return;
			}
			cSetPasscodeBadTries(0);
			auto gate = WalletPasscodeGate();
			if (retain) {
				vault.setRetention(remember->checked());
				gate.grant = vault.grant(session.uniqueId());
			} else {
				gate.passcode = std::move(job.passcode);
			}
			state->reported = true;
			box->closeBox();
			args.passed(std::move(gate));
		}));
	};
	QObject::connect(field, &Ui::MaskedInputField::submitted, submit);
	state->submit = box->addButton(tr::lng_passcode_submit(), submit);
	box->boxClosing() | rpl::on_next([=] {
		if (!state->reported) {
			state->reported = true;
			if (args.cancelled) {
				args.cancelled();
			}
		}
	}, box->lifetime());
}

}
