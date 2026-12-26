#include "ItemTagCatalog.h"
#include "Data/ItemTagJson.h"
#include <algorithm>
#include <fstream>

namespace {
	// ファイルから読む。読めなければ false
	bool Load(std::vector<ItemTagData>& out) {
		std::ifstream file(ItemTagJson::kFilePath);
		if (!file.is_open()) { return false; }

		nlohmann::ordered_json root;
		try {
			file >> root;
		} catch (...) {
			return false;
		}
		if (!root.is_object()) { return false; }
		out = ItemTagJson::ReadCatalog(root);
		return true;
	}

	std::vector<ItemTagData>& Tags() {
		static std::vector<ItemTagData> tags = [] {
			std::vector<ItemTagData> loaded;
			Load(loaded);
			return loaded;
			}();
		return tags;
	}
}

namespace ItemTagCatalog {

	const std::vector<ItemTagData>& All() {
		return Tags();
	}

	const ItemTagData* Find(const std::string& key) {
		const std::vector<ItemTagData>& tags = Tags();
		const auto it = std::find_if(tags.begin(), tags.end(), [&key](const ItemTagData& t) { return t.key == key; });
		return it == tags.end() ? nullptr : &*it;
	}

	void Reload() {
		std::vector<ItemTagData> loaded;
		if (Load(loaded)) { Tags() = std::move(loaded); }
	}
}
