#pragma once
#include <string>
#include <vector>

// 攻撃の選び方
enum class AttackOrder {
	Sequence,	// 上から順に使い、最後まで使ったら最初に戻る
	Random,		// ランダムに選ぶ(同じ攻撃は続けない。多く並べた攻撃ほど選ばれやすい)
	Count
};

// 攻撃の段階1つ分。HPが減ると次の段階へ進む(前の段階には戻らない)
struct AttackPhase {
	float hpRate = 1.0f;			// HPがこの割合以下になったら入る(最初の段階は使わない)
	AttackOrder order = AttackOrder::Sequence;
	float waitTimeRate = 1.0f;		// 攻撃の間の待ち時間の倍率
	float moveSpeedRate = 1.0f;		// 移動速度の倍率
	std::vector<std::string> attacks;	// 使う攻撃(Attacks.json の名前)
};
