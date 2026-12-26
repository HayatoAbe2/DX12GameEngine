#include "AttackSelector.h"
#include "Objects/Attack/AttackCatalog.h"
#include "RunRandom/RunRandom.h"

void AttackSelector::Start(const std::vector<AttackPhase>& phases) {
	phases_.clear();
	for (const AttackPhase& setting : phases) {
		Phase phase{ .setting = setting };
		for (const std::string& name : setting.attacks) {
			if (auto attack = AttackCatalog::Find(name)) { phase.attacks.push_back(std::move(attack)); }
		}
		phases_.push_back(std::move(phase));
	}
	phaseIndex_ = 0;
	sequenceIndex_ = 0;
	attack_.reset();
	SelectNext();
}

bool AttackSelector::UpdatePhase(float hp, float maxHp) {
	// 一度に大きく減ったときは、途中の段階を飛ばす
	size_t next = phaseIndex_;
	for (size_t i = phaseIndex_ + 1; i < phases_.size(); ++i) {
		if (hp <= maxHp * phases_[i].setting.hpRate) { next = i; }
	}
	if (next == phaseIndex_) { return false; }

	phaseIndex_ = next;
	sequenceIndex_ = 0;
	SelectNext();
	return true;
}

std::vector<float> AttackSelector::GetPhaseHpRates() const {
	std::vector<float> rates;
	for (size_t i = 1; i < phases_.size(); ++i) { rates.push_back(phases_[i].setting.hpRate); }
	return rates;
}

void AttackSelector::SelectNext() {
	if (phases_.empty() || phases_[phaseIndex_].attacks.empty()) {
		attack_.reset();
		return;
	}

	const Phase& phase = phases_[phaseIndex_];
	if (phase.setting.order == AttackOrder::Random) {
		attack_ = PickRandom(phase.attacks);
	} else {
		attack_ = phase.attacks[sequenceIndex_];
		sequenceIndex_ = (sequenceIndex_ + 1) % phase.attacks.size();
	}
}

std::shared_ptr<const AttackData> AttackSelector::PickRandom(const std::vector<std::shared_ptr<const AttackData>>& attacks) const {
	std::vector<std::shared_ptr<const AttackData>> candidates;
	for (const auto& attack : attacks) {
		if (attack != attack_) { candidates.push_back(attack); }
	}
	if (candidates.empty()) { return attacks.front(); } // 1種類しかない
	return candidates[RunRandom::Get().Int(RandomStream::AI, 0, int(candidates.size()) - 1)];
}
