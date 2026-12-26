#include "storage/storage_clear_legacy.h"

#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

namespace Storage {
namespace details {

std::vector<QString> CollectFiles(
		const QString &base,
		size_type limit,
		const base::flat_set<QString> &skip) {
	Expects(base.endsWith('/'));
	Expects(limit > 0);

	const auto path = QFile::encodeName(base);
	const auto folder = path.mid(0, path.size() - 1);
	const auto directory = opendir(folder.constData());
	if (!directory) {
		return {};
	}
	const auto guard = gsl::finally([&] { closedir(directory); });

	auto result = std::vector<QString>();
	while (const auto entry = readdir(directory)) {
		const auto local = entry->d_name;
		if (!strcmp(local, ".") || !strcmp(local, "..")) {
			continue;
		}

		const auto full = path + QByteArray(local);
		const auto data = full.constData();
		struct stat statbuf = { 0 };
		if (stat(data, &statbuf) != 0 || S_ISDIR(statbuf.st_mode)) {
			continue;
		}

		auto name = QFile::decodeName(local);
		if (!skip.contains(name)) {
			result.push_back(std::move(name));
		}
		if (result.size() == limit) {
			break;
		}
	}
	return result;

}

bool RemoveLegacyFile(const QString &path) {
	const auto native = QFile::encodeName(path);
	return unlink(native.constData()) == 0;
}

}
}
