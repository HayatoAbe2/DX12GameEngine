#pragma once
#include "Bullet.h"
#include "BulletParticles.h"
#include "GameCommon.h"

class MapCheck;
class EffectManager;

/// <summary>
/// 弾の更新・描画
/// </summary>
class BulletManager {
public:
	// enemies: 追尾するプレイヤーの弾が狙う敵
	void Update(MapCheck* mapCheck, EffectManager* effectManager, DamageAreaManager* damageAreaManager,
		const Vector2& playerPosition, const std::vector<BulletTarget>& enemies);
	void Draw();
	void Reset();

	// 弾の追加(発射)
	void AddBullet(std::unique_ptr<Bullet> newBullet);
	std::vector<Bullet*> GetBullets();

	// 武器が置く範囲攻撃の追加先(武器は弾と同じく、ここを通して範囲攻撃を出す)
	void SetDamageAreaManager(DamageAreaManager* damageAreaManager) { damageAreaManager_ = damageAreaManager; }
	DamageAreaManager* GetDamageAreaManager() const { return damageAreaManager_; }
	// 武器が範囲攻撃を置くときに、壁を調べるためのマップ判定
	void SetMapCheck(MapCheck* mapCheck) { mapCheck_ = mapCheck; }
	MapCheck* GetMapCheck() const { return mapCheck_; }
private:
	// 弾
	std::vector<std::unique_ptr<Bullet>> bullets_;
	// 更新中に分裂で増えた弾(全部の更新が終わってから bullets_ に足す)
	std::vector<std::unique_ptr<Bullet>> splitBullets_;
	// 全部の弾の光の粒
	BulletParticles particles_;
	// 範囲攻撃の追加先(持ち主は GameScene)
	DamageAreaManager* damageAreaManager_ = nullptr;
	// マップ判定(持ち主は GameScene)
	MapCheck* mapCheck_ = nullptr;
};

