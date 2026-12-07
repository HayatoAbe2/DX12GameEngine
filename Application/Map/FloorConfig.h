#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Map/Room/RoomData.h"

// フロア設定ファイル(FloorEditorが編集)
constexpr const char* kFloorConfigPath = "Resources/Data/Floor/FloorConfig.json";

// ボス部屋(最後の部屋)の階層の上限
constexpr int kMaxBossDepth = 20;

// 階層で種類を固定する部屋(ボスや確定ショップなど)
struct FixedRoom {
	int depth = 1;
	RoomType type = RoomType::Shop;
};

// ランダムに選ばれる部屋タイプ1つ分の設定
struct RoomTypeRate {
	RoomType type = RoomType::Combat;
	float weight = 0.0f;           // 出現の重み
	float repeatMultiplier = 1.0f; // 直前の部屋が同じタイプのとき、重みに掛ける倍率(0なら連続しない)
	int minDepth = 1;              // この階層より前には出さない
};

// 報酬の確率(部屋タイプごと)。数値は割合ではなく重み
struct RewardRate {
	// 報酬の種類
	float money = 0.0f;
	float weapon = 0.0f;
	float passive = 0.0f;
	float heal = 0.0f;		// 回復アイテム(最大HPの kHealRewardRate を回復)

	// 武器のレアリティ
	float common = 0.0f;
	float rare = 0.0f;
	float epic = 0.0f;
	float legendary = 0.0f;

	// 金額
	int moneyAmount = 30;
};

// 難易度1つ分の設定(通常の戦闘部屋だけに使う)
struct DifficultyLevel {
	float weight = 1.0f;		// 選ばれる重み
	float enemyCountRate = 1.0f;// 敵の出現数の倍率(出現する敵の種類数に掛けて四捨五入。最低1)
	float damageRate = 1.0f;	// 敵の攻撃力の倍率
	float hpRate = 1.0f;		// 敵のHPの倍率
	float moneyRate = 1.0f;		// お金の倍率(敵が落とすお金・部屋の報酬のお金)
};

/// <summary>
/// フロアの構成と確率の設定。生成・抽選のロジックもここに置く(乱数は呼び出し側から渡す)
/// </summary>
struct FloorConfig {
	// ボス部屋の階層(この階層の部屋がボスで、フロアの最後の部屋。倒して出口に入るとクリア)
	int bossDepth = 10;

	// 階層で種類を固定する部屋(ボスは bossDepth で決まるので入れない)
	std::vector<FixedRoom> fixedRooms = {
		{ 1, RoomType::Combat },
		{ 5, RoomType::Shop },
	};

	// 部屋タイプの確率
	std::vector<RoomTypeRate> roomRates = {
		{ RoomType::Combat, 81.0f, 1.0f, 1 },
		{ RoomType::Elite,   9.0f, 1.0f, 1 },
		{ RoomType::Shop,   10.0f, 1.0f, 1 },
		{ RoomType::Event,   0.0f, 1.0f, 1 },
	};

	// 報酬の確率
	RewardRate combatReward = { .money = 40, .weapon = 40, .passive = 20, .heal = 10,
		.common = 70, .rare = 25, .epic = 5, .legendary = 0, .moneyAmount = 30 };
	RewardRate eliteReward  = { .money = 20, .weapon = 40, .passive = 40, .heal = 10,
		.common = 10, .rare = 50, .epic = 30, .legendary = 10, .moneyAmount = 70 };
	RewardRate bossReward   = { .money = 0, .weapon = 0, .passive = 1, .heal = 0,
		.common = 0, .rare = 0, .epic = 0, .legendary = 0, .moneyAmount = 30 }; // ボスはパッシブ固定

	// 通常の戦闘部屋の難易度(1〜5)。3が敵データそのまま。
	// 1段階ごとに 攻撃力±10%、HP±25%、出現数±20%、お金±15%
	std::array<DifficultyLevel, kMaxDifficulty> difficulties = { {
		{ 10.0f, 0.6f, 0.8f, 0.50f, 0.70f },
		{ 20.0f, 0.8f, 0.9f, 0.75f, 0.85f },
		{ 40.0f, 1.0f, 1.0f, 1.00f, 1.00f },
		{ 20.0f, 1.2f, 1.1f, 1.25f, 1.15f },
		{ 10.0f, 1.4f, 1.2f, 1.50f, 1.30f },
	} };

	// 難易度を決める(1〜5)。roll は 0以上1未満。重みが全て0なら基準の難易度
	int ChooseDifficulty(float roll) const;

	// 難易度の設定(範囲外・難易度なしなら、全て等倍の設定)
	const DifficultyLevel& DifficultyOf(int difficulty) const;

	// その階層で固定されている種類(固定がなければ空)
	std::optional<RoomType> FixedTypeAt(int depth) const;

	// その階層の部屋の種類が決まっているか(ボス・固定の部屋)。決まっていれば選択肢は1つだけにする
	bool IsFixedDepth(int depth) const;

	// 部屋タイプごとの実際の確率(roomRates と同じ並び。合計1、抽選できる物がなければ全て0)。
	// depth: これから決める部屋の階層 / parent: 直前の部屋のタイプ
	std::vector<float> RoomTypeProbabilities(int depth, RoomType parent) const;

	// 階層 depth の部屋のタイプを決める。ボス(最後の部屋) → 固定 → ランダムの順。roll は 0以上1未満
	RoomType RoomTypeAt(int depth, RoomType parent, float roll) const;

	// 報酬を決める。rollKind: 種類用 / rollRarity: レアリティ用(どちらも 0以上1未満)
	RewardPlan ChooseReward(RoomType type, float rollKind, float rollRarity) const;

	const RewardRate& RewardOf(RoomType type) const;
	RewardRate& RewardOf(RoomType type) { return const_cast<RewardRate&>(std::as_const(*this).RewardOf(type)); }
};

// 部屋タイプの名前(ファイルのキー・表示用・部屋ファイルの接頭辞)
const char* RoomTypeKey(RoomType type);                  // "Combat" など
const char* RoomTypeLabel(RoomType type);                // 「戦闘」など
const char* RoomFilePrefix(RoomType type);               // "combatRoom" など(+ 番号 + .json)。強敵はボスの部屋を使う
bool ParseRoomType(const std::string& text, RoomType& out);
