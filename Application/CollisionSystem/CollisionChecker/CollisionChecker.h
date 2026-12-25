#pragma once
#include "Objects/Character/Character.h"

class Player;
class Enemy;
class Bullet;
class Camera;
class EffectManager;
class BulletManager;
class DamageAreaManager;
class DamageArea;
class EnemyManager;
class MapCheck;

/// <summary>
/// 詳細な衝突判定と衝突時処理
/// </summary>
class CollisionChecker {
public:
	CollisionChecker(EffectManager* effectManager, DamageAreaManager* damageAreaManager, Camera* camera) :
		effectManager_(effectManager), damageAreaManager_(damageAreaManager), camera_(camera) {
	}

	// プレイヤーと敵弾
	void CheckPlayer(Player* player, Bullet* bullet);
	// プレイヤーとエリア
	void CheckPlayer(Player* player, DamageArea* area);

	// 敵と自弾
	void CheckEnemy(Enemy* enemy, Bullet* bullet, Player* player);
	// 敵とエリア
	void CheckEnemy(Enemy* enemy, DamageArea* area, Player* player);

	// 接触ダメージ確認
	void CheckContactDamage(Player* player, Enemy* enemy);

	// 押し出し処理
	void CheckPush(Character* characterA, Character* characterB, MapCheck* mapCheck);

private:
	// ログ: プレイヤーが受けたダメージ・敵に与えたダメージ(当たる前のHPとの差で数える)
	void LogTaken(Player* player, float hpBefore, const std::string& source, const std::string& attacker);
	void LogDealt(Enemy* enemy, float hpBefore, const std::string& source);
	// 炎上を溜める(buildup: 攻撃の蓄積量。炎上を持たない攻撃は0)
	// プレイヤーのパッシブの補正を掛け、確率で通常の敵の発動に必要な量をまるごと足す
	void AddBurnBuildup(Enemy* enemy, float buildup, const Player* player);
	// 凍結のスタックを溜める(凍った瞬間にエフェクトを出す)
	void AddFreezeStack(Enemy* enemy, float stack);

	EffectManager* effectManager_;
	DamageAreaManager* damageAreaManager_;
	Camera* camera_;

	// 重なり量に対して押し出す大きさ
	const float kPushRate = 0.2f;

	// 最大移動距離(元の位置から移動しすぎるのを抑制)
	float maxDistance = 0.25f;
};

