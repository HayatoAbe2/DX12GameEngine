#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "Data/ItemTagJson.h"
#include "Data/PassiveSerializer.h"
#include "Editor/EditorFile.h"

/// <summary>
/// 名前変更のとき、その名前を参照している他のデータファイルを探して書き換える
/// ・敵の名前     → Resources/Data/Spawn/Enemy/*.json の "spawnRates[].name" と、Resources/Data/Attacks/Attacks.json の召喚の "enemy"
/// ・攻撃の名前   → Resources/Data/Enemies/Enemies.json の "attacks[]" と "attackPhases[].attacks[]"
/// ・タグの識別名 → Resources/Data/Weapons/*.json と Passives.json の "tags[]"
/// </summary>
namespace NameReferences {

	constexpr const char* kSpawnDir = "Resources/Data/Spawn/Enemy";
	constexpr const char* kEnemyFile = "Resources/Data/Enemies/Enemies.json";
	constexpr const char* kAttackFile = "Resources/Data/Attacks/Attacks.json";
	constexpr const char* kWeaponDir = "Resources/Data/Weapons";

	struct Result {
		bool ok = true;                       // false なら1つも書き換えていない
		std::vector<std::string> locations;   // 参照していた場所(表示用)
		std::string error;
	};

	namespace detail {
		// 書き換えるファイル1つ分
		struct Pending { std::string path; nlohmann::ordered_json before; nlohmann::ordered_json after; };

		// すべて保存する。途中で失敗したときは、書き換え済みのファイルを元に戻す
		inline void WriteAll(const std::vector<Pending>& pending, Result& result) {
			for (size_t i = 0; i < pending.size(); ++i) {
				if (EditorFile::WriteJson(pending[i].path, pending[i].after)) { continue; }
				for (size_t k = 0; k < i; ++k) { EditorFile::WriteJson(pending[k].path, pending[k].before); }
				result.ok = false;
				result.error = "書き込めません: " + pending[i].path;
				return;
			}
		}

		// 値が oldName の文字列を newName に置き換える(newName が空なら数えるだけ)
		inline int ReplaceInArray(nlohmann::ordered_json& array, const std::string& oldName, const std::string& newName, const char* field) {
			int count = 0;
			if (!array.is_array()) { return 0; }
			for (auto& item : array) {
				nlohmann::ordered_json* target = &item;
				if (field) {
					if (!item.is_object() || !item.contains(field)) { continue; }
					target = &item[field];
				}
				if (target->is_string() && target->get<std::string>() == oldName) {
					if (!newName.empty()) { *target = newName; }
					++count;
				}
			}
			return count;
		}
	}

	// 敵の名前を使っている出現率ファイルと、召喚する攻撃を探す。apply が true なら書き換えて保存する
	// (途中で失敗したときは、書き換え済みのファイルを元に戻す)
	inline Result FindOrRenameEnemyUsers(const std::string& oldName, const std::string& newName, bool apply) {
		Result result;
		std::vector<detail::Pending> pending;

		for (const std::string& fileName : EditorFile::ListFiles(kSpawnDir, { ".json" })) {
			const std::string path = (std::filesystem::path(kSpawnDir) / fileName).generic_string();
			nlohmann::ordered_json root;
			if (!EditorFile::ReadJson(path, root)) {
				result.ok = false;
				result.error = "読めないファイルがあります: " + path;
				return result;
			}
			if (!root.is_object() || !root.contains("spawnRates")) { continue; }

			nlohmann::ordered_json after = root;
			const int n = detail::ReplaceInArray(after["spawnRates"], oldName, apply ? newName : std::string(), "name");
			if (n > 0) {
				result.locations.push_back("出現率「" + fileName + "」");
				pending.push_back({ path, std::move(root), std::move(after) });
			}
		}

		// 召喚する攻撃
		nlohmann::ordered_json attacks;
		if (!EditorFile::ReadJson(kAttackFile, attacks) || !attacks.is_object()) {
			result.ok = false;
			result.error = std::string("読めないファイルがあります: ") + kAttackFile;
			return result;
		}
		nlohmann::ordered_json afterAttacks = attacks;
		bool usedByAttack = false;
		for (auto& [attackName, attack] : afterAttacks.items()) {
			if (!attack.is_object() || !attack.contains("shots") || !attack["shots"].is_array()) { continue; }
			int count = 0;
			for (auto& shot : attack["shots"]) {
				if (!shot.is_object() || !shot.contains("shape") || !shot["shape"].is_object()) { continue; }
				auto& shape = shot["shape"];
				if (shape.contains("enemy") && shape["enemy"] == oldName) {
					if (apply) { shape["enemy"] = newName; }
					++count;
				}
			}
			if (count > 0) {
				result.locations.push_back("攻撃「" + attackName + "」の召喚");
				usedByAttack = true;
			}
		}
		if (usedByAttack) { pending.push_back({ kAttackFile, std::move(attacks), std::move(afterAttacks) }); }

		if (apply) { detail::WriteAll(pending, result); }
		return result;
	}

	// タグの一覧(tagCatalog)を保存し、識別名の変更を、付けてある武器とパッシブにも反映する
	inline Result SaveItemTags(const nlohmann::ordered_json& tagCatalog, const ItemTagChanges& changes) {
		Result result;
		std::vector<detail::Pending> pending;

		std::vector<std::string> paths = { PassiveSerializer::kFilePath };
		for (const std::string& fileName : EditorFile::ListFiles(kWeaponDir, { ".json" })) {
			paths.push_back((std::filesystem::path(kWeaponDir) / fileName).generic_string());
		}
		paths.push_back(ItemTagJson::kFilePath);

		for (const std::string& path : paths) {
			nlohmann::ordered_json before;
			if (!EditorFile::ReadJson(path, before) || !before.is_object()) {
				result.ok = false;
				result.error = "読めないファイルがあります: " + path;
				return result;
			}
			if (path == ItemTagJson::kFilePath) {
				pending.push_back({ path, std::move(before), tagCatalog });
				continue;
			}

			nlohmann::ordered_json after = before;
			bool changed = false;
			for (auto& [key, item] : after.items()) {
				if (!item.is_object()) { continue; }
				ItemTags tags = ItemTagJson::Read(item);
				if (!tags.Replace(changes)) { continue; }
				ItemTagJson::Write(item, tags);
				result.locations.push_back(key);
				changed = true;
			}
			if (changed) { pending.push_back({ path, std::move(before), std::move(after) }); }
		}

		detail::WriteAll(pending, result);
		return result;
	}

	// 攻撃の名前を使っている敵を探す。apply が true なら書き換えて保存する
	inline Result FindOrRenameAttackUsers(const std::string& oldName, const std::string& newName, bool apply) {
		Result result;
		nlohmann::ordered_json root;
		if (!EditorFile::ReadJson(kEnemyFile, root) || !root.is_object()) {
			result.ok = false;
			result.error = std::string("読めないファイルがあります: ") + kEnemyFile;
			return result;
		}
		for (auto& [enemyName, enemy] : root.items()) {
			if (!enemy.is_object()) { continue; }
			const std::string replacement = apply ? newName : std::string();
			int count = 0;
			if (enemy.contains("attacks")) { count += detail::ReplaceInArray(enemy["attacks"], oldName, replacement, nullptr); }
			if (enemy.contains("attackPhases")) {
				for (auto& phase : enemy["attackPhases"]) {
					if (!phase.is_object() || !phase.contains("attacks")) { continue; }
					count += detail::ReplaceInArray(phase["attacks"], oldName, replacement, nullptr);
				}
			}
			if (count > 0) { result.locations.push_back("敵「" + enemyName + "」"); }
		}
		if (apply && !result.locations.empty() && !EditorFile::WriteJson(kEnemyFile, root)) {
			result.ok = false;
			result.error = std::string("書き込めません: ") + kEnemyFile;
		}
		return result;
	}
}
