#pragma once

#include "base/weak_ptr.h"
#include "storage/cache/storage_cache_types.h"

namespace Main {
class Session;
}

namespace Test {

class Runner;


struct WebCacheRemoval {
	Storage::Cache::Key key;
	base::weak_ptr<Main::Session> session;
	bool smallDone = false;
	bool bigDone = false;
	Storage::Cache::Error smallError;
	Storage::Cache::Error bigError;

	[[nodiscard]] bool finished() const;

	[[nodiscard]] bool ok() const;
};

[[nodiscard]] QString WebCacheRemovalText(const WebCacheRemoval &removal);

[[nodiscard]] std::shared_ptr<const WebCacheRemoval> RemoveWebDocumentCache(
	not_null<Main::Session*> session,
	const QByteArray &url);

void AppendWebDocumentCacheSelfTest(not_null<Runner*> runner);

}
