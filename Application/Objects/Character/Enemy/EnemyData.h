#pragma once
#include <optional>
#include <string>
#include <vector>
#include "EnemyStatus.h"
#include "Objects/Attack/AttackPhase.h"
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
	// 画面に出す名前と肩書き(ボスのHPバーなど。空でもよい)
	std::string displayName;
	std::string title;

	// モデル
	std::string modelName;
	// アニメーション
	std::array<CharacterAnimation,static_cast<int>(EnemyAnimations::Count)> animations;

	// ステータス
	EnemyStatus status;

	// 攻撃の段階(必ず1つ以上。先頭が最初の段階で、HPが減ると次へ進む)
	std::vector<AttackPhase> attackPhases = std::vector<AttackPhase>(1);

	// どの段階でも攻撃しないなら false
	bool HasAttack() const {
		for (const AttackPhase& phase : attackPhases) {
			if (!phase.attacks.empty()) { return true; }
		}
		return false;
	}

	// 一度の出現数幅
	int minSpawnCount = 1;
	int maxSpawnCount = 1;
};
