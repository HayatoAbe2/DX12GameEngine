#include "StackTuning.h"
#include "Tuning/TuningParams.h"

float StackTuning::GetThreshold(StatusTarget target) const {
	switch (target) {
	case StatusTarget::Player:     return thresholdPlayer;
	case StatusTarget::EliteEnemy: return thresholdElite;
	case StatusTarget::BossEnemy:  return thresholdBoss;
	default:                       return thresholdNormal;
	}
}

void StackTuning::Bind(const std::string& group, float thresholdDragSpeed) {
	auto& p = TuningParams::Get();
	p.Bind(group, "thresholdPlayer", "発動に必要な量 プレイヤー", &thresholdPlayer, thresholdDragSpeed);
	p.Bind(group, "thresholdNormal", "発動に必要な量 通常の敵", &thresholdNormal, thresholdDragSpeed);
	p.Bind(group, "thresholdElite", "発動に必要な量 強敵", &thresholdElite, thresholdDragSpeed);
	p.Bind(group, "thresholdBoss", "発動に必要な量 ボス", &thresholdBoss, thresholdDragSpeed);
	p.Bind(group, "decayDelay", "減り始めるまでの時間(秒)", &decayDelay);
	p.Bind(group, "decaySpeed", "減る速さ(1秒あたり)", &decaySpeed, 0.1f);
	p.Bind(group, "duration", "発動している時間(秒)", &duration);
}
