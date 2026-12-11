#pragma once
#include "Objects/Item/Passive/Passive.h"
#include <memory>
#include <span>
#include <string>

/// <summary>
/// パッシブアイテムの登録テーブル。
/// 新しいパッシブは PassiveItems.cpp の kPassives に1行足すだけで、抽選・生成の対象になる。
/// </summary>
namespace PassiveCatalog {

	// 1種類分の定義
	struct Definition {
		const char* name;			// アイテム名(説明の上に表示)
		const char* description;	// アイテム説明(UTF-8、改行は\n)
		const char* spritePath;		// アイコン画像
		// 生成関数
		std::unique_ptr<Passive>(*create)(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx);
	};

	// 登録されているすべてのパッシブ(番号 = 添字)
	std::span<const Definition> All();

	// 登録数
	inline size_t Count() { return All().size(); }

	// 番号のパッシブを作る(名前・説明・画像も設定済み)
	std::unique_ptr<Passive> Create(size_t index, PassiveContext ctx);
}
