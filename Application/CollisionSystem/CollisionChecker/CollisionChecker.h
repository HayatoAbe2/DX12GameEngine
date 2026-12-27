#pragma once
#include "Objects/Character/Character.h"
#include <vector>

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

	// 敵と自弾。当たったら true
	bool CheckEnemy(Enemy* enemy, Bullet* bullet, Player* player);
	// 電撃を、弾が当たった敵(first)から近くの敵へ伝える(電撃の弾でなければ何もしない)
	void SpreadVolt(Enemy* first, Bullet* bullet, Player* player, const std::vector<Enemy*>& enemies, const MapCheck* mapCheck);
	// 弾が、触れた相手の弾を消す
	void CheckEraseBullet(Bullet* eraser, Bullet* other);
	// 弾が、まわりの敵を引き寄せる
	void PullEnemy(Enemy* enemy, Bullet* bullet, const MapCheck* mapCheck);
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
	// 攻撃に付いた状態異常を溜める(凍った瞬間にエフェクトを出す)
	// attacker: 炎上の補正(パッシブ)を持つ攻撃者。敵の攻撃なら nullptr
	void ApplyStatus(Character* target, const StatusStack& stack, const Player* attacker);

	// 引き寄せる速さの倍率(強敵・ボスには効きにくくする)
	static constexpr float kPullRateElite = 0.5f;
	static constexpr float kPullRateBoss = 0.2f;

	EffectManager* effectManager_;
	DamageAreaManager* damageAreaManager_;
	Camera* camera_;

	// 重なり量に対して押し出す大きさ
	const float kPushRate = 0.2f;

	// 最大移動距離(元の位置から移動しすぎるのを抑制)
	float maxDistance = 0.25f;
};

