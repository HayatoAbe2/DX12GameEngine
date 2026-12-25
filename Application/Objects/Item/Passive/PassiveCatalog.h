#pragma once
#include "Objects/Item/Passive/PassiveData.h"
#include <memory>
#include <span>
#include <string>

/// <summary>
/// パッシブアイテムの一覧(Resources/Data/Passives/Passives.json)
/// 新しいパッシブはパッシブエディタで作る。並び順は抽選の番号になるので、
/// 同じシードで同じものを出すには、途中に入れたり消したりせず、末尾に足すか「抽選で出る」を切る
/// </summary>
namespace PassiveCatalog {

	// すべてのパッシブ(番号 = 添字)。最初に使ったときに読み込む
	std::span<const std::shared_ptr<const PassiveData>> All();

	// 識別名から探す(無ければ nullptr)
	std::shared_ptr<const PassiveData> Find(const std::string& key);

	// ファイルから読み直す(読めなければ今のまま)
	void Reload();
}
