#pragma once
#include <string>
#include <vector>
#include <Externals/nlohmann/json.hpp>
#include "Objects/Attack/AttackData.h"
#include "Data/DataIssue.h"

/// <summary>
/// 攻撃のデータをJSONから読み込む
/// </summary>
namespace AttackSerializer {

	inline constexpr const char* kAttackFilePath = "Resources/Data/Attacks/Attacks.json";
	// 攻撃で使う弾(武器のjsonの "bullet" と同じ形式)
	inline constexpr const char* kBulletFilePath = "Resources/Data/Attacks/Bullets.json";

	// JSON(1つ分)から読み込む。欠けている項目は既定値になる。弾は名前だけ入れる
	AttackData FromJson(const std::string& key, const nlohmann::json& j);

	// 設定の問題点を調べる
	std::vector<DataIssue> Validate(const AttackData& attack);
}
