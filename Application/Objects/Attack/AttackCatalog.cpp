#include "AttackCatalog.h"
#include "Data/AttackSerializer.h"
#include "Data/WeaponSerializer.h"
#include <format>
#include <fstream>
#include <map>
#include <Windows.h>

namespace {
	using Attacks = std::map<std::string, std::shared_ptr<const AttackData>>;

	// デバッグ出力(Visual Studioの出力ウィンドウ)
	void Log(const std::string& message) {
		OutputDebugStringA(("[AttackCatalog] " + message + "\n").c_str());
	}

	// 読めなければ false
	bool ReadObject(const char* path, nlohmann::json& out) {
		std::ifstream file(path);
		if (!file.is_open()) {
			Log(std::format("cannot open: {}", path));
			return false;
		}
		try {
			file >> out;
		} catch (const std::exception& e) {
			Log(std::format("parse error: {} ({})", path, e.what()));
			return false;
		}
		return out.is_object();
	}

	bool Load(Attacks& out) {
		nlohmann::json bullets;
		nlohmann::json attacks;
		if (!ReadObject(AttackSerializer::kBulletFilePath, bullets) || !ReadObject(AttackSerializer::kAttackFilePath, attacks)) { return false; }

		out.clear();
		for (const auto& [key, value] : attacks.items()) {
			AttackData attack = AttackSerializer::FromJson(key, value);

			// 弾の名前を設定に置き換える(見つからない弾の発射は使わない)
			std::vector<AttackShot> shots;
			for (AttackShot& shot : attack.shots) {
				if (!shot.UsesBullet()) {
					shots.push_back(std::move(shot));
					continue;
				}
				const auto bullet = bullets.find(shot.bulletName);
				if (bullet == bullets.end()) {
					Log(std::format("{}: bullet not found: {}", key, shot.bulletName));
					continue;
				}
				shot.bullet = WeaponSerializer::BulletFromJson(*bullet);
				shot.bullet.source = attack.name; // ログ用
				shots.push_back(std::move(shot));
			}
			attack.shots = std::move(shots);

			for (const DataIssue& issue : AttackSerializer::Validate(attack)) {
				Log(key + ": " + issue.message);
			}
			out.emplace(key, std::make_shared<const AttackData>(std::move(attack)));
		}
		return true;
	}

	Attacks& All() {
		static Attacks attacks = [] {
			Attacks loaded;
			Load(loaded);
			return loaded;
			}();
		return attacks;
	}
}

namespace AttackCatalog {

	std::shared_ptr<const AttackData> Find(const std::string& key) {
		const Attacks& attacks = All();
		const auto it = attacks.find(key);
		return it == attacks.end() ? nullptr : it->second;
	}

	std::vector<std::string> GetNames() {
		std::vector<std::string> names;
		for (const auto& [key, attack] : All()) { names.push_back(key); }
		return names;
	}

	void Reload() {
		Attacks loaded;
		if (Load(loaded)) { All() = std::move(loaded); }
	}
}
