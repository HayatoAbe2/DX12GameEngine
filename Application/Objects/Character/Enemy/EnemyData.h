#pragma once
#include <optional>
#include <string>
#include <vector>
#include "EnemyStatus.h"
#include "Objects/Character/CharacterAnimation.h"
#include <array>

/// <summary>
/// 敵が使うアニメーション
/// </summary>
enum class EnemyAnimations {
	Idle,
	Attack,
	Dead,
	Hit,

	Count
};

/// <summary>
/// 敵データ
/// </summary>
struct EnemyData {
	// モデル
	std::string modelName;
	// アニメーション
	std::array<CharacterAnimation,static_cast<int>(EnemyAnimations::Count)> animations;

	// ステータス
	EnemyStatus status;

	// 攻撃(Attacks.json の名前)。上から順に使い、最後まで使ったら最初に戻る
	std::vector<std::string> attacks;

	// 一度の出現数幅
	int minSpawnCount = 1;
	int maxSpawnCount = 1;
};
