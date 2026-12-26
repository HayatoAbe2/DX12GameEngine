#pragma once
#include <algorithm>
#include <map>
#include <set>
#include <string>

// 武器とパッシブに共通の、効果や特徴のタグ1つ分(種類はタグエディタで増減する)
struct ItemTagData {
	std::string key;	// 識別名(jsonのキー。武器・パッシブにはこの名前で書く)
	std::string name;	// 表示名
	std::string note;	// 付ける目安

	bool operator==(const ItemTagData&) const = default;
};

// 識別名の変更(前の名前 → 新しい名前。空なら外す)
using ItemTagChanges = std::map<std::string, std::string>;

/// <summary>
/// 武器・パッシブ1つに付いているタグ(いくつでも付けられる)
/// </summary>
class ItemTags {
public:
	bool Has(const std::string& key) const { return keys_.contains(key); }
	void Set(const std::string& key, bool enabled) {
		if (enabled) { keys_.insert(key); } else { keys_.erase(key); }
	}
	bool IsEmpty() const { return keys_.empty(); }
	const std::set<std::string>& GetKeys() const { return keys_; }

	// 同じタグを1つでも持っているか
	bool HasCommon(const ItemTags& other) const {
		return std::any_of(keys_.begin(), keys_.end(), [&other](const std::string& key) { return other.Has(key); });
	}

	// 識別名の変更を反映する。変わったら true
	bool Replace(const ItemTagChanges& changes) {
		std::set<std::string> replaced;
		for (const std::string& key : keys_) {
			const auto it = changes.find(key);
			const std::string& newKey = it == changes.end() ? key : it->second;
			if (!newKey.empty()) { replaced.insert(newKey); }
		}
		if (replaced == keys_) { return false; }
		keys_ = std::move(replaced);
		return true;
	}

private:
	std::set<std::string> keys_;	// 名前順(付けた順番で保存内容が変わらないように)
};
