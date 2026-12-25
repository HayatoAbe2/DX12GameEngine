#pragma once
#include <string>
#include <vector>
#include <Externals/nlohmann/json.hpp>
#include "Objects/Item/Passive/PassiveData.h"
#include "Data/DataIssue.h"

/// <summary>
/// パッシブのデータとJSONの変換(ゲームの読み込みとエディタの保存で共通)
/// </summary>
namespace PassiveSerializer {

	inline constexpr const char* kFilePath = "Resources/Data/Passives/Passives.json";

	// JSON(1つ分)から読み込む。欠けている項目は既定値になる
	PassiveData FromJson(const std::string& key, const nlohmann::json& j);

	// 保存用のJSON
	nlohmann::ordered_json ToJson(const PassiveData& passive);

	// 設定の問題点を調べる
	std::vector<DataIssue> Validate(const PassiveData& passive);
}
