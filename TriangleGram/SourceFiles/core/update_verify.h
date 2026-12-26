#pragma once


#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <map>
#include <optional>
#include <vector>

namespace Core::Updates {

inline constexpr auto kEnvelopeMagic = "TDUP";
inline constexpr auto kEnvelopeFormat = quint32(2);

enum class Channel : uchar {
	Stable = 0,
	Beta = 1,
	CanaryPublic = 2,
	CanaryPrivate = 3,
};

[[nodiscard]] QByteArray ChannelName(Channel channel);
[[nodiscard]] std::optional<Channel> ChannelFromName(const QByteArray &name);

enum class Os : uchar {
	Windows = 0,
	Mac = 1,
	Linux = 2,
};

enum class Arch : uchar {
	X86 = 0,
	X64 = 1,
	Arm = 2,
};

struct Target {
	Os os = Os::Windows;
	Arch arch = Arch::X86;

	friend inline bool operator==(Target a, Target b) {
		return (a.os == b.os) && (a.arch == b.arch);
	}
};

[[nodiscard]] QByteArray OsName(Os os);
[[nodiscard]] QByteArray ArchName(Arch arch);

[[nodiscard]] std::optional<Target> TargetFromPlatformKey(
	const QByteArray &key);

inline constexpr auto kMaxPayloadSize = quint32(256 * 1024 * 1024);

[[nodiscard]] constexpr quint64 MakeUpdateVersion(
		quint32 base,
		quint32 counter) {
	return (quint64(base) << 32) | quint64(counter);
}

[[nodiscard]] constexpr quint32 UpdateVersionBase(quint64 version) {
	return quint32(version >> 32);
}

[[nodiscard]] constexpr quint32 UpdateVersionCounter(quint64 version) {
	return quint32(version & 0xFFFFFFFFULL);
}

struct ManifestKey {
	QByteArray id;
	bool ed25519 = false;
	QByteArray x;
	QByteArray y;
	qint64 expires = 0;
};

struct Manifest {
	quint32 version = 0;
	qint64 issued = 0;
	qint64 expires = 0;
	std::vector<ManifestKey> keys;

	std::map<QByteArray, std::vector<std::vector<QByteArray>>> channels;

	std::vector<QByteArray> revoked;
	QByteArray bytes;
	QByteArray signature;
};

[[nodiscard]] std::optional<Manifest> ParseVerifiedManifest(
	const QByteArray &json,
	const QByteArray &signature,
	const QByteArray &rootPublicKeyPem,
	QString *error = nullptr);

struct EnvelopeSignature {
	QByteArray keyId;
	QByteArray bytes;
};

struct Envelope {
	Channel channel = Channel::Stable;
	Target target;
	quint64 version = 0;
	qint64 created = 0;
	QByteArray manifest;
	QByteArray manifestSignature;
	std::vector<EnvelopeSignature> signatures;
	QByteArray payload;

	QByteArray signedRegion;
};

[[nodiscard]] bool IsV2UpdateFile(const QByteArray &data);

[[nodiscard]] std::optional<Envelope> ParseEnvelope(
	const QByteArray &data,
	QString *error = nullptr);

[[nodiscard]] QByteArray SigningInput(const Envelope &envelope);

[[nodiscard]] bool VerifySignature(
	const ManifestKey &key,
	const QByteArray &signingInput,
	const QByteArray &signature,
	QString *error = nullptr);

[[nodiscard]] bool VerifyChannelAuthorization(
	const Manifest &manifest,
	Channel channel,
	const QByteArray &signingInput,
	const std::vector<EnvelopeSignature> &signatures,
	qint64 now,
	QString *error = nullptr);

[[nodiscard]] bool ChannelPolicyAllows(
	Channel build,
	bool betaSet,
	Channel package,
	quint64 packageVersion,
	quint64 runningVersion);

struct VerifiedUpdate {
	Envelope envelope;

	Manifest manifest;

	bool adoptManifest = false;
};

[[nodiscard]] std::optional<VerifiedUpdate> VerifyUpdate(
	const QByteArray &data,
	Channel buildChannel,
	bool betaSet,
	Target expectedTarget,
	quint64 runningVersion,
	const std::optional<Manifest> &held,
	const QByteArray &rootPublicKeyPem,
	qint64 now,
	QString *error = nullptr);

}
