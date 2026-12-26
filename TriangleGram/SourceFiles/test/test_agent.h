#pragma once

namespace Test {

[[nodiscard]] bool Active();

void ApplyStartupOverrides();

void Fire(const QString &event);

[[nodiscard]] bool HasFired(const QString &event);

[[nodiscard]] std::optional<QString> FixtureSecret(const QString &name);

[[nodiscard]] std::optional<QString> TwoStepPassword();

struct GramAccountFixture {
	std::vector<QString> words;
	QString address;
	QString addressRaw;
};
[[nodiscard]] std::optional<GramAccountFixture> GramAccount();

[[nodiscard]] QString GramAccountLivePath();
[[nodiscard]] QString GramAccountGoldenPath();

struct GramAccountRewrite {
	bool live = false;
	bool golden = false;
};
[[nodiscard]] GramAccountRewrite RewriteGramAccountWords(
	const std::vector<QString> &words,
	const QString &addressRaw);

[[nodiscard]] bool StageGramAccountLiveWords(
	const std::vector<QString> &prefix,
	const QString &addressRaw);

[[nodiscard]] bool RestoreGramAccountLiveWords(
	const std::vector<QString> &words,
	const QString &addressRaw);

void Start();

}
