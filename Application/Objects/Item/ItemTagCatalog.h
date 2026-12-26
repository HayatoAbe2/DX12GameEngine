#pragma once
#include "Objects/Item/ItemTag.h"
#include <string>
#include <vector>

/// <summary>
/// タグの種類の一覧(Resources/Data/Tags/ItemTags.json)。種類はタグエディタで増減する
/// </summary>
namespace ItemTagCatalog {

	// すべてのタグ(ファイルの並び順)。最初に使ったときに読み込む
	const std::vector<ItemTagData>& All();

	// 識別名から探す(無ければ nullptr)
	const ItemTagData* Find(const std::string& key);

	// ファイルから読み直す(読めなければ今のまま)
	void Reload();
}
