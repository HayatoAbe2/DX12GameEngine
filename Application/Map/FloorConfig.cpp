#include "Map/FloorConfig.h"
#include <algorithm>
#include <cmath>

namespace {

// 重みから1つ選ぶ。roll は 0以上1未満。重みが0以下の項目は選ばれない。全部0なら -1
int PickIndex(const float* weights, int count, float roll) {
	float total = 0.0f;
	for (int i = 0; i < count; ++i) {
		if (weights[i] > 0.0f) { total += weights[i]; }
	}
	if (total <= 0.0f) { return -1; }

	const float target = std::clamp(roll, 0.0f, 1.0f) * total;
	float accumulated = 0.0f;
	int last = -1;
	for (int i = 0; i < count; ++i) {
		if (weights[i] <= 0.0f) { continue; }
		accumulated += weights[i];
		last = i;
		if (target < accumulated) { return i; }
	}
	return last; // 丸め誤差で届かなかったとき
}

} // namespace

std::optional<RoomType> FloorConfig::FixedTypeAt(int depth) const {
	for (const auto& fixed : fixedRooms) {
		if (fixed.depth == depth) { return fixed.type; }
	}
	return std::nullopt;
}

bool FloorConfig::IsFixedDepth(int depth) const {
	return depth >= bossDepth || FixedTypeAt(depth).has_value();
}

std::vector<float> FloorConfig::RoomTypeProbabilities(int depth, RoomType parent) const {
	std::vector<float> weights(roomRates.size(), 0.0f);
	float total = 0.0f;
	for (size_t i = 0; i < roomRates.size(); ++i) {
		const RoomTypeRate& rate = roomRates[i];
		if (depth < rate.minDepth) { continue; }

		float w = (std::max)(rate.weight, 0.0f);
		if (rate.type == parent) { w *= (std::max)(rate.repeatMultiplier, 0.0f); } // 連続の補正
		weights[i] = w;
		total += w;
	}

	if (total > 0.0f) {
		for (float& w : weights) { w /= total; }
	}
	return weights;
}

RoomType FloorConfig::RoomTypeAt(int depth, RoomType parent, float roll) const {
	if (depth >= bossDepth) { return RoomType::Boss; } // 最後の部屋はボス

	if (const auto fixed = FixedTypeAt(depth)) { return *fixed; }

	const std::vector<float> p = RoomTypeProbabilities(depth, parent);
	const int index = PickIndex(p.data(), int(p.size()), roll);
	return index >= 0 ? roomRates[index].type : RoomType::Combat; // 抽選できる物がなければ戦闘
}

int FloorConfig::BaseEnemyCount(RoomType type, int depth) const {
	if (type == RoomType::Boss || type == RoomType::Elite) { return kSingleEnemyCount; }
	if (enemyCounts.empty()) { return kSingleEnemyCount; }

	// 開始階層が depth 以下の設定のうち、いちばん深いもの。なければ、いちばん浅い設定
	const EnemyCountStep* shallowest = &enemyCounts.front();
	const EnemyCountStep* current = nullptr;
	for (const EnemyCountStep& step : enemyCounts) {
		if (step.minDepth < shallowest->minDepth) { shallowest = &step; }
		if (step.minDepth <= depth && (!current || step.minDepth > current->minDepth)) { current = &step; }
	}
	return (current ? current : shallowest)->count;
}

int FloorConfig::CombatEnemyCount(int depth, int difficulty) const {
	const float count = float(BaseEnemyCount(RoomType::Combat, depth)) * DifficultyOf(difficulty).enemyCountRate;
	return (std::max)(1, int(std::lround(count)));
}

int FloorConfig::EnemyMoney(float moneyRate) const {
	return int(std::lround(float(enemyMoney) * moneyRate));
}

int ShopPrices::WeaponPrice(Rarity rarity) const {
	switch (rarity) {
	case Rarity::Rare:      return rare;
	case Rarity::Epic:      return epic;
	case Rarity::Legendary: return legendary;
	default:                return common;
	}
}

int ShopPrices::Apply(int price, float rate) {
	return std::clamp(int(float(price) * rate), 0, kMaxShopPrice);
}

int FloorConfig::ChooseDifficulty(int depth, float roll) const {
	float weights[kMaxDifficulty] = {};
	for (int i = 0; i < kMaxDifficulty; ++i) {
		if (depth >= difficulties[i].minDepth) { weights[i] = difficulties[i].weight; }
	}
	const int index = PickIndex(weights, kMaxDifficulty, roll);
	return index >= 0 ? index + kMinDifficulty : kBaseDifficulty;
}

const DifficultyLevel& FloorConfig::DifficultyOf(int difficulty) const {
	static const DifficultyLevel kNormal{};
	if (difficulty < kMinDifficulty || difficulty > kMaxDifficulty) { return kNormal; }
	return difficulties[difficulty - kMinDifficulty];
}

const std::vector<int>& FloorConfig::CombatRoomsOf(RoomSize size) const {
	const int base = std::clamp(int(size), 0, kRoomSizeCount - 1);
	for (int distance = 0; distance < kRoomSizeCount; ++distance) {
		for (int index : { base - distance, base + distance }) {
			if (index >= 0 && index < kRoomSizeCount && !combatRooms[index].empty()) { return combatRooms[index]; }
		}
	}
	return combatRooms[base];
}

const RewardRate& FloorConfig::RewardOf(RoomType type) const {
	switch (type) {
	case RoomType::Elite: return eliteReward;
	case RoomType::Boss:  return bossReward;
	default:              return combatReward;
	}
}

RewardPlan FloorConfig::ChooseReward(RoomType type, float rollKind, float rollRarity) const {
	const RewardRate& rate = RewardOf(type);
	RewardPlan plan;

	const float kinds[4] = { rate.money, rate.weapon, rate.passive, rate.heal };
	const int kind = PickIndex(kinds, 4, rollKind);
	switch (kind) {
	case 1:
		plan.type = RewardType::Weapon;
		break;
	case 2:
		plan.type = RewardType::Passive;
		break;
	case 3:
		plan.type = RewardType::Heal;
		break;
	default: // お金(全て0のときもここ)
		plan.type = RewardType::Money;
		break;
	}

	if (plan.type == RewardType::Money) {
		plan.amount = rate.moneyAmount;
	} else if (plan.type == RewardType::Weapon) {
		const float rarities[4] = { rate.common, rate.rare, rate.epic, rate.legendary };
		static constexpr Rarity kRarities[4] = { Rarity::Common, Rarity::Rare, Rarity::Epic, Rarity::Legendary };
		const int index = PickIndex(rarities, 4, rollRarity);
		plan.rarity = index >= 0 ? kRarities[index] : Rarity::Common;
	}
	return plan;
}

const char* RoomTypeKey(RoomType type) {
	switch (type) {
	case RoomType::Start:  return "Start";
	case RoomType::Combat: return "Combat";
	case RoomType::Boss:   return "Boss";
	case RoomType::Elite:  return "Elite";
	case RoomType::Shop:   return "Shop";
	case RoomType::Event:  return "Event";
	case RoomType::Goal:   return "Goal";
	case RoomType::Tutorial: return "Tutorial";
	default:               return "Combat";
	}
}

const char* RoomTypeLabel(RoomType type) {
	switch (type) {
	case RoomType::Start:  return "スタート";
	case RoomType::Combat: return "戦闘";
	case RoomType::Boss:   return "ボス";
	case RoomType::Elite:  return "強敵";
	case RoomType::Shop:   return "ショップ";
	case RoomType::Event:  return "イベント";
	case RoomType::Goal:   return "ゴール";
	case RoomType::Tutorial: return "チュートリアル";
	default:               return "?";
	}
}

const char* RoomFilePrefix(RoomType type) {
	switch (type) {
	case RoomType::Start:  return "startRoom";
	case RoomType::Combat: return "combatRoom";
	case RoomType::Boss:   return "bossRoom";
	case RoomType::Elite:  return "bossRoom"; // 強敵はボスの部屋を使う(FloorGenerator::LoadRoom と同じ)
	case RoomType::Shop:   return "shopRoom";
	case RoomType::Event:  return "eventRoom";
	case RoomType::Goal:   return "goalRoom";
	case RoomType::Tutorial: return "tutorialRoom";
	default:               return "combatRoom";
	}
}

const char* RoomSizeKey(RoomSize size) {
	switch (size) {
	case RoomSize::Small: return "Small";
	case RoomSize::Large: return "Large";
	default:              return "Medium";
	}
}

const char* RoomSizeLabel(RoomSize size) {
	switch (size) {
	case RoomSize::Small: return "小";
	case RoomSize::Large: return "大";
	default:              return "中";
	}
}

bool ParseRoomSize(const std::string& text, RoomSize& out) {
	for (int i = 0; i < kRoomSizeCount; ++i) {
		if (text == RoomSizeKey(RoomSize(i))) {
			out = RoomSize(i);
			return true;
		}
	}
	return false;
}

bool ParseRoomType(const std::string& text, RoomType& out) {
	for (RoomType t : { RoomType::Start, RoomType::Combat, RoomType::Boss, RoomType::Elite,
						RoomType::Shop, RoomType::Event, RoomType::Goal }) {
		if (text == RoomTypeKey(t)) {
			out = t;
			return true;
		}
	}
	return false;
}
