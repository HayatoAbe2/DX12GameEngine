#pragma once
#include "GameCommon.h"
#include "Objects/Character/Enemy/Enemy.h"
#include "RandomSettings/RandomSettings.h"
#include "Map/FloorManager/FloorManager.h"

class MapCheck;
class MapTile;
class Player;
class BulletManager;
class ItemManager;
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
	void CreateEnemy(Vector3 pos, const std::string& name, const DifficultyLevel& difficulty = {});

	// 次の更新で出現させる(デバッグ・エディタ用。名前は GetEnemyNames() のもの)
	// isPractice: 練習用にする(倒してもお金・武器を落とさず、倒した数にも数えない)
	// hpRate: 出てきたときの残りHPの割合(攻撃の途中の段階を試す用)
	void RequestSpawn(Vector3 pos, const std::string& name, bool isPractice = false, float hpRate = 1.0f);
	void Reset();
	// mapTile: 今の部屋の地形(出現地点が足りないとき、空いた床を探す)
	void Load(RandomSettings* random, const MapTile& mapTile);
	void SpawnCheck(const Vector3& playerPos, MapCheck* mapCheck);

	std::vector<Enemy*> GetEnemies();
	// 出現しているボス(生きているものを優先。いなければ nullptr)
	const Enemy* GetBoss() const;
	// 登場のカットインを出すボス(出現し終わったときに1回だけ返す。それ以外は nullptr)
	const Enemy* TakeBossIntro();
	// 画面に見せる用のモデル(ゲーム中の敵とは別に作る。敵データに無ければ nullptr)
	std::unique_ptr<Model> CreateDisplayModel(const std::string& name) const;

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
	// 出現地点を足すときの、他の出現地点との間隔と、部屋の入り口からの距離
	static constexpr float kExtraSpawnInterval = 3.0f;
	static constexpr float kExtraSpawnEntranceDistance = 6.0f;
	EffectManager* effectManager_ = nullptr;

	// 出現地点が count に足りない分を、空いた床に足す(足せる床がなければ、足りないまま)
	void AddExtraSpawnPositions(std::vector<Vector2>& positions, int count, const MapTile& mapTile) const;

	void LoadEnemyData();

	// 敵データの設定どおりのアニメーションを読み込む
	static EnemyAnimator::Animations LoadAnimations(const EnemyData& data);

	// 名前から敵を生成する(見つからなければ空)
	// count: 出す数(0なら、敵データの出現数の幅から抽選する)
	std::vector<std::unique_ptr<Enemy>> MakeEnemies(Vector3 pos, const std::string& name, const DifficultyLevel& difficulty = {}, int count = 0);

	// 敵が、自分のまわりに別の敵を召喚する(次の更新で出現する)。1体でも出せたら true
	bool Summon(const Enemy& summoner, const SummonShape& shape);
	// 召喚する位置を、angle の向きから順に探す(壁の向こうや穴の上には出さない)。無ければ false
	bool FindSummonPosition(const Vector2& center, float angle, float distance, const EnemyStatus& status, Vector2& outPos) const;
	static constexpr int kSummonDirectionCount = 12;	// 位置を探す向きの数
	static constexpr float kSummonDistanceRates[] = { 1.0f, 0.6f };	// 位置を探す距離(設定の何倍か)

	// 今の部屋に出る敵の格
	EnemyRank GetRoomEnemyRank() const;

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
		std::string name;
		bool isPractice = false;
		float hpRate = 1.0f;
	};
	std::vector<SpawnRequest> spawnRequests_;

	// 召喚の予約(敵の更新の途中で敵を増やさないため、次の更新で処理する)
	struct SummonRequest {
		Vector3 pos;
		std::string name;
		uint32_t summonerId = 0;
	};
	std::vector<SummonRequest> summonRequests_;
	uint32_t nextEnemyId_ = 1;	// 次に作る敵の番号
	const MapCheck* mapCheck_ = nullptr;	// 今の部屋の地形(Update で受け取る)
};

