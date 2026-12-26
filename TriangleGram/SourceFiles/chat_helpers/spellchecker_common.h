#pragma once

#ifndef TDESKTOP_DISABLE_SPELLCHECK

#include "storage/storage_cloud_blob.h"
#include "base/unique_qptr.h"

namespace Main {
class Session;
}

namespace Spellchecker {

struct Dict : public Storage::CloudBlob::Blob {
	QString channel;
};

int64 GetDownloadSize(int id);
MTP::DedicatedLoader::Location GetDownloadLocation(int id);

[[nodiscard]] QString DictionariesPath();
[[nodiscard]] QString DictPathByLangId(int langId);
bool UnpackDictionary(const QString &path, int langId);
[[nodiscard]] bool DictionaryExists(int langId);
bool RemoveDictionary(int langId);
[[nodiscard]] bool IsEn(int langId);

std::vector<Dict> Dictionaries();
rpl::producer<> DictionariesChanged();
void RefreshDictionariesManifest(not_null<Main::Session*> session);

void Start(not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<QString> ButtonManageDictsState(
	not_null<Main::Session*> session);

std::vector<int> DefaultLanguages();

class DictLoader : public Storage::CloudBlob::BlobLoader {
public:
	DictLoader(
		QObject *parent,
		not_null<Main::Session*> session,
		int id,
		MTP::DedicatedLoader::Location location,
		const QString &folder,
		int64 size,
		Fn<void()> destroyCallback);

	void destroy() override;

	rpl::lifetime &lifetime() {
		return _lifetime;
	}

private:
	void unpack(const QString &path) override;
	void fail() override;

	Fn<void()> _destroyCallback;

	rpl::lifetime _lifetime;

};

std::shared_ptr<base::unique_qptr<DictLoader>> GlobalLoader();
rpl::producer<int> GlobalLoaderChanged();

}

#endif
