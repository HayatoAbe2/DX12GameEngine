#pragma once
#include "Bullet.h"
#include "GameCommon.h"

class MapCheck;
class EffectManager;

/// <summary>
/// 弾の更新・描画
/// </summary>
class BulletManager {
public:
	void Update(MapCheck* mapCheck, EffectManager* effectManager, DamageAreaManager* damageAreaManager);
	void Draw(Camera* camera);
	void Reset();

	// 弾の追加(発射)
	void AddBullet(std::unique_ptr<Bullet> newBullet);
	std::vector<Bullet*> GetBullets();

	// 武器が置く範囲攻撃の追加先(武器は弾と同じく、ここを通して範囲攻撃を出す)
	void SetDamageAreaManager(DamageAreaManager* damageAreaManager) { damageAreaManager_ = damageAreaManager; }
	DamageAreaManager* GetDamageAreaManager() const { return damageAreaManager_; }
private:
	// 弾
	std::vector<std::unique_ptr<Bullet>> bullets_;
	// 範囲攻撃の追加先(持ち主は GameScene)
	DamageAreaManager* damageAreaManager_ = nullptr;
};

