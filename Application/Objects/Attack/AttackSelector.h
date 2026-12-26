#pragma once
#include "Objects/Attack/AttackData.h"
#include "Objects/Attack/AttackPhase.h"
#include <memory>
#include <vector>

/// <summary>
/// 次に使う攻撃を選ぶ。HPに合わせて段階を進め、段階ごとの選び方で決める
/// </summary>
class AttackSelector {
public:
	// 段階の設定を読み込み、最初の攻撃を選ぶ(見つからない攻撃は使わない)
	void Start(const std::vector<AttackPhase>& phases);

	// 今のHPに合う段階へ進む。進んだら、その段階の攻撃を選び直して true
	bool UpdatePhase(float hp, float maxHp);
	// 次の攻撃を選ぶ
	void SelectNext();

	// 2つ目以降の段階に入るHPの割合
	std::vector<float> GetPhaseHpRates() const;

	// 次に使う攻撃(実行中はその攻撃)。今の段階に攻撃が無ければ nullptr
	const std::shared_ptr<const AttackData>& GetAttack() const { return attack_; }

	// 今の段階の倍率
	float GetWaitTimeRate() const { return phases_.empty() ? 1.0f : phases_[phaseIndex_].setting.waitTimeRate; }
	float GetMoveSpeedRate() const { return phases_.empty() ? 1.0f : phases_[phaseIndex_].setting.moveSpeedRate; }

private:
	struct Phase {
		AttackPhase setting;
		std::vector<std::shared_ptr<const AttackData>> attacks;
	};

	// ランダムに1つ選ぶ(前と同じ攻撃は、ほかに無いときだけ選ぶ)
	std::shared_ptr<const AttackData> PickRandom(const std::vector<std::shared_ptr<const AttackData>>& attacks) const;

	std::vector<Phase> phases_;
	size_t phaseIndex_ = 0;		// 今の段階
	size_t sequenceIndex_ = 0;	// 順番に使うときの、次の番号
	std::shared_ptr<const AttackData> attack_;
};
