#include "PassiveCatalog.h"
#include "Data/PassiveSerializer.h"
#include <algorithm>
#include <fstream>
#include <vector>

namespace {
	using List = std::vector<std::shared_ptr<const PassiveData>>;

	// ファイルから読む。読めなければ false
	bool Load(List& out) {
		std::ifstream file(PassiveSerializer::kFilePath);
		if (!file.is_open()) { return false; }

		// 並び順が抽選の番号になるので、ファイルの順のまま読む
		nlohmann::ordered_json root;
		try {
			file >> root;
		} catch (...) {
			return false;
		}
		if (!root.is_object()) { return false; }

		out.clear();
		for (const auto& [key, value] : root.items()) {
			out.push_back(std::make_shared<const PassiveData>(PassiveSerializer::FromJson(key, nlohmann::json(value))));
		}
		return true;
	}

	List& Passives() {
		static List list = [] {
			List loaded;
			Load(loaded);
			return loaded;
			}();
		return list;
	}
}

namespace PassiveCatalog {

	std::span<const std::shared_ptr<const PassiveData>> All() {
		return Passives();
	}

	std::shared_ptr<const PassiveData> Find(const std::string& key) {
		const List& list = Passives();
		const auto it = std::find_if(list.begin(), list.end(), [&](const auto& p) { return p->key == key; });
		return it == list.end() ? nullptr : *it;
	}

	void Reload() {
		List loaded;
		if (Load(loaded)) { Passives() = std::move(loaded); }
	}
}
