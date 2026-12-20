#pragma once
#include "GameCommon.h"
#include "Objects/Character/Enemy/Enemy.h"
#include "RandomSettings/RandomSettings.h"
#include "Map/FloorManager/FloorManager.h"

class MapCheck;
class Player;
class BulletManager;
class ItemManager;
class WeaponManager;
class EffectManager;

/// <summary>
/// 敵の管理
/// </summary>
class EnemyManager {
public:
	EnemyManager(FloorManager* floorManager) { floorManager_ = floorManager; LoadEnemyData(); }

	// 登録されている敵の名前(ソート済み)
	std::vector<std::string> GetEnemyNames() const;

	// 敵データ(Enemies.json)を読み込み直す。次に出現する敵から反映される
	void ReloadEnemyData() { LoadEnemyData(); }

	void Update(MapCheck* mapCheck, Player* player, BulletManager* bulletManager, ItemManager* itemManager);
	// 描画(不透明なモデル)
	void Draw();
	// 透明なものの描画。不透明なものをすべて描いた後に呼ぶ
	void DrawTransparent();
	// アウトライン用マスクの描画(OutlineMaskパス中に、Drawの後で呼ぶ)
	void DrawOutline();
	// 状態異常のアイコン(頭上)。UIの描画で呼ぶ
	void DrawStatusUI();

	// 敵スポーン
	void Spawn(std::vector<std::unique_ptr<Enemy>> enemy);

	// 敵を抽選して出現予約(difficulty: 部屋の難易度。HP・攻撃力に倍率がかかる)
	void CreateEnemy(Vector3 pos, WeaponManager* weaponManager, const std::string& name, const DifficultyLevel& difficulty = {});

	// 次の更新で出現させる(デバッグ・エディタ用。名前は GetEnemyNames() のもの)
	// isPractice: 練習用にする(倒してもお金・武器を落とさず、倒した数にも数えない)
	void RequestSpawn(Vector3 pos, WeaponManager* weaponManager, const std::string& name, bool isPractice = false);
	void Reset();
	void Load(WeaponManager* weaponManager, RandomSettings* random);
	void SpawnCheck(const Vector3& playerPos, MapCheck* mapCheck);

	std::vector<Enemy*> GetEnemies();

	// 撃破エフェクトを出す先
	void SetEffectManager(EffectManager* effectManager) { effectManager_ = effectManager; }
	bool HasRemainEnemies() const { return !inactiveEnemies_.empty(); }
private:
	// 敵1体が落とすお金(難易度の倍率を掛ける)
	static constexpr int kDropMoney = 15;
	// 武器を落とす抽選(0~kWeaponDropRollMax の乱数が kWeaponDropThreshold 以上なら落とす)
	static constexpr int kWeaponDropRollMax = 100;
	static constexpr int kWeaponDropThreshold = 95;
	// 出現数の予定がない部屋の出現数
	static constexpr int kDefaultSpawnCount = 3;				// 基本
	static constexpr int kSpawnIncreaseDepths[] = { 2, 4, 6 };	// この深さを超えるごとに1体増やす
	static constexpr int kBossSpawnCount = 1;					// ボス部屋
	EffectManager* effectManager_ = nullptr;

	void LoadEnemyData();

	// 名前から敵を生成する(見つからなければ空)
	std::vector<std::unique_ptr<Enemy>> MakeEnemies(Vector3 pos, WeaponManager* weaponManager, const std::string& name, const DifficultyLevel& difficulty = {});

	FloorManager* floorManager_ = nullptr;

	std::vector<std::unique_ptr<Enemy>> activeEnemies_ = {};
	std::vector<std::vector<std::unique_ptr<Enemy>>> inactiveEnemies_ = {};

	std::unique_ptr<ParticleSystem> deathParticle_ = nullptr;

	std::vector<bool> isSpawned_;
	std::vector<AABB2D> spawnArea_;
	std::vector<Vector2> spawnPos_;

	// 敵データ
	std::unordered_map<std::string, EnemyData> enemyDataMap_;

	// すぐ出現させる予約(生成を描画の途中で行わないため、次の更新で処理する)
	struct SpawnRequest {
		Vector3 pos;
		WeaponManager* weaponManager = nullptr;
		std::string name;
		bool isPractice = false;
	};
	std::vector<SpawnRequest> spawnRequests_;
};

