#pragma once

namespace TdE2E {
class TemporaryKeyPair;
}

namespace Wallet::PhraseShares {

inline constexpr auto kPublicKeySize = 32;
inline constexpr auto kSeedLength = 215;
inline constexpr auto kDecryptedKeyPartId = uint32(0x8b90dd08);

[[nodiscard]] std::optional<QByteArray> DecryptShare(
	const TdE2E::TemporaryKeyPair &keys,
	const QByteArray &data);

[[nodiscard]] std::optional<QByteArray> CombineShares(
	const std::vector<QByteArray> &shares);

[[nodiscard]] QByteArray SeedFromWords(const std::vector<QString> &words);

[[nodiscard]] std::vector<QByteArray> SplitSeed(
	const QByteArray &seed,
	int count);

[[nodiscard]] std::optional<QByteArray> EncryptShare(
	const QByteArray &holderPublicKey,
	const QByteArray &share);

}
