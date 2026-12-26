#pragma once
#include "PassiveData.h"
#include <string>
#include <vector>

/// <summary>
/// パッシブの説明文に効果の値を入れる
/// 「{chance}で炎上」のように書くと、値が入って「10%で炎上」になる。値を変えても説明文がずれない
/// 倍率は「{damageRate:diff}上昇」のように書くと、100%との差が入って「30%上昇」になる
/// </summary>
namespace PassiveText {

	// 説明文に使える値1つ分
	struct Value {
		std::string key;	// {} の中に書く名前
		std::string text;	// 入る文字
		std::string label;	// 何の値か(エディタの表示用)
	};

	// 使える値の一覧(同じ名前があるときは、2つ目から damage2, damage3 … になる)
	std::vector<Value> CollectValues(const PassiveData& data);

	// 値を入れた説明文を作る(知らない名前はそのまま残す)
	std::string Format(const PassiveData& data);

	// 説明文の中の、使えない名前
	std::vector<std::string> FindUnknownKeys(const PassiveData& data);
}
