#pragma once
#include "Objects/Weapon/WeaponStatus.h"

/// <summary>
/// 弾の設定の入力欄(武器エディタと攻撃エディタで共通)
/// </summary>
namespace BulletFields {

	// 誰が撃つ弾か(状態異常の目安の出し方が変わる)
	enum class User {
		Player,
		Enemy,
	};

	// 基本(ダメージ・大きさ・弾速・寿命・ノックバック・色)
	void DrawBasic(BulletData& bullet);

	// 弾の性質(移動・当たったとき)
	void DrawTraits(BulletData& bullet, User user);

	// 途中変化(飛んでいる間に起こること)の一覧
	void DrawChanges(std::vector<BulletChange>& changes);
}
