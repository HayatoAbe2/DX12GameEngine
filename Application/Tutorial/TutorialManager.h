#pragma once
#include "GameCommon.h"

class Player;
class EnemyManager;
class EffectManager;
class ItemManager;
class WeaponManager;
class Weapon;

// チュートリアルの段階(この順に進む)
enum class TutorialStage {
	Move,			// 歩く
	PickupWeapon,	// 床の武器を拾う
	ShootDummy,		// ダミーの敵を撃つ
	PickupSecond,	// 2本目の武器を拾う
	SwapWeapon,		// 武器を持ち替える
	Dodge,			// 回避で穴を越える
	Clear,			// 終わり(出口から1階へ)

	Count
};

/// <summary>
/// チュートリアル部屋の進み具合
/// 段階ごとの条件を満たしたら次の段階へ進み、その段階を終えたら開くゲート(区切りのバリア)を開ける
/// ゲートは部屋データの InstancedModel で、タグを kTutorialGateTag、group を開く段階の名前(StageKey)にする
/// </summary>
class TutorialManager {
public:
	// 部屋に入ったときに呼ぶ(チュートリアル部屋なら最初の段階から始め、それ以外なら止める)
	// チュートリアル部屋では武器を外し、落下ダメージをなくす
	void Enter(bool isTutorialRoom, Player* player, EnemyManager* enemyManager);
	// 部屋のアイテム・敵を読み込んだ後に呼ぶ(床に武器を2本置き、ダミーの敵を出す)
	// 読み込みで落ちているアイテム・敵は消えるので、その後に置く
	void PlaceRoomObjects(ItemManager* itemManager, EnemyManager* enemyManager, WeaponManager* weaponManager);
	// 段階の進み具合を見る(遊んでいる間、毎フレーム呼ぶ)
	void Update(Player* player, EnemyManager* enemyManager, EffectManager* effectManager, float deltaTime);
	// 今の段階を終わったことにする(デバッグ用)
	void Skip(Player* player, EnemyManager* enemyManager, EffectManager* effectManager);

	bool IsActive() const { return isActive_; }
	TutorialStage GetStage() const { return stage_; }

	// 段階の名前(ゲートの group に書く名前)
	static const char* StageKey(TutorialStage stage);
	// 段階の表示名(デバッグ表示用)
	static const char* StageLabel(TutorialStage stage);

private:
	// 今の段階の条件を満たしたか
	bool IsStageDone(Player* player, EnemyManager* enemyManager) const;
	// 今の段階を終えて、次の段階へ進む
	void CompleteStage(Player* player, EnemyManager* enemyManager, EffectManager* effectManager);
	// 段階を始めたときの様子を覚える
	void BeginStage(Player* player, EnemyManager* enemyManager);
	// 段階を終えたら開くゲートを開ける(開けたゲートがあれば true)
	bool OpenGates(TutorialStage stage, EffectManager* effectManager);
	// 開けたゲートを縮める
	void UpdateOpeningGates(float deltaTime);

	// 部屋の目印の位置(なければ false)
	static bool FindMarker(const char* tag, Vector3& position);

	bool isActive_ = false;
	TutorialStage stage_ = TutorialStage::Move;

	// ---- 段階を始めたときの様子 ----
	const Weapon* startMain_ = nullptr;
	const Weapon* startSub_ = nullptr;
	size_t startEnemyCount_ = 0;

	// 歩いた距離(Move)
	float movedDistance_ = 0.0f;
	Vector2 lastPlayerPos_ = {};

	// 回避の目印(Dodge。この目印より出口側へ渡ったら終わり)
	bool hasDodgeMarker_ = false;
	Vector2 dodgeMarker_ = {};

	// 開けたゲートが縮み終わるまでの残り時間
	float gateOpenTimer_ = 0.0f;
};
