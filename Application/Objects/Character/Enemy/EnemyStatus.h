#pragma once
#include <optional>

// 接触ダメージ
struct ContactDamage {
	float damage;
};

// 敵の特殊性能
struct EnemyTrait {
	std::optional<ContactDamage> contactDamage; // 接触ダメージ
};

/// <summary>
/// 敵ステータス構造体
/// </summary>
struct EnemyStatus {
	// hp
	float hp = 10;
	// 半径
	float radius = 0.5f;
	// 移動の速さ
	float moveSpeed = 0.1f;
	// 検知範囲
	float defaultSearchRadius = 8.0f;
	// 攻撃開始範囲
	float attackRadius = 9.0f;
	// スタン時間を減らす量
	float stunResist = 0;
	// 飛行する
	bool canFly = false;
	// その場から動かない(歩かず、押されてもノックバックでも動かない。壁越しでも攻撃する)
	bool isFixed = false;
	// 特殊性能
	EnemyTrait traits;
};