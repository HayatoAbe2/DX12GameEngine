#pragma once
#include "Objects/Attack/AttackData.h"
#include <memory>
#include <string>
#include <vector>

/// <summary>
/// 攻撃と、攻撃で使う弾の一覧(Resources/Data/Attacks)
/// </summary>
namespace AttackCatalog {

	// 識別名から探す(無ければ nullptr)
	std::shared_ptr<const AttackData> Find(const std::string& key);

	// すべての攻撃の識別名(ソート済み)
	std::vector<std::string> GetNames();

	// ファイルから読み直す(読めなければ今のまま)。実行中の攻撃は前の内容のまま続く
	void Reload();
}
