#include "CollisionChecker.h"
#include "Sound/SePlayer.h"
#include "GameCommon.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Character/Enemy/Enemy.h"
#include "Objects/Bullet/Bullet.h"
#include "Objects/DamageArea/DamageAreaManager.h"
#include "Effect/EffectManager.h"
#include "Effect/HitStop/HitStop.h"
#include "Effect/CameraShake/CameraShake.h"
#include "Map/MapCheck.h"
#include "RunLogger/RunLogger.h"

#include <algorithm>

namespace {
	constexpr float kHitEffectHeight = 0.5f; // 弾・ダメージエリアのヒットエフェクトを出す高さ
}

void CollisionChecker::LogTaken(Player* player, float hpBefore, const std::string& source, const std::string& attacker) {
	// 実際に減ったぶん(無敵などで減らなければ記録しない)
	float lost = hpBefore - (std::max)(player->GetHP(), 0.0f);
	if (lost > 0.0f) {
		RunLogger::Get().TakeDamage(source, attacker, lost, player->GetHP(), player->GetMaxHP());
	}
}

void CollisionChecker::LogDealt(Enemy* enemy, float hpBefore, const std::string& source) {
	// 実際に減ったぶん(倒しきったときの余りは数えない)
	float dealt = hpBefore - (std::max)(enemy->GetStatus().hp, 0.0f);
	RunLogger::Get().DealDamage(source, dealt);
}

void CollisionChecker::ApplyStatus(Character* target, const StatusStack& stack, const Player* attacker) {
	const StatusModifier modifier = attacker ? attacker->GetAttackModifier().status : StatusModifier{};
	if (target->AddStatusStack(stack, modifier)) {
		effectManager_->SpawnFreezeEffect(target->GetTransform().translate, target->GetRadius());
	}
}

void CollisionChecker::CheckPlayer(Player* player, Bullet* bullet) {

	// 敵の弾でなかったらor無敵時間なら判定しない(回避中は無敵でも、回避したことを知らせるために調べる)
	if (bullet->GetTeam() == Team::Player ||
		(player->IsInvincible() && !player->IsDodging())) {
		return;
	}

	// 突き抜ける弾(ブーメラン・光線)は、同じ相手に続けて当たらない
	if (bullet->IsDead() || !bullet->CanHit(player)) return;

	Segment2D segment = { bullet->GetPrePos(), bullet->GetCollider().center };
	Circle circle = { player->GetRadius() + bullet->GetCollider().radius, ToXZ(player->GetTransform().translate) };
	if (CheckCollision(segment, circle)) {
		if (player->IsDodging()) {
			// 回避
			player->OnDodge();
		} else {
			// プレイヤーにヒット
			float hpBefore = player->GetHP();
			player->Hit(bullet->GetDamage(), bullet->GetPrePos());
			LogTaken(player, hpBefore, bullet->GetData().source, bullet->GetData().owner);
			// 減速・状態異常の蓄積
			if (bullet->GetData().traits.onHitEnemy.slow) { player->Slow(); }
			ApplyStatus(player, bullet->GetData().traits.onHitEnemy.GetStatusStack(), nullptr);
			HitStop::Request(HitStop::kPlayerHit);
			if (bullet->GetData().traits.move.boomerang || bullet->IsBeam()) {
				bullet->RecordHit(player);
			}
			bullet->Hit();
			bullet->OnHitAnything(effectManager_, damageAreaManager_);

			CameraShake::Start(camera_, CameraShake::kPlayerHit);
			// 爆発のエフェクトは OnHitAnything の中で出す(ここでも出すと2回になる)
			if (!bullet->GetData().traits.onHitAnything.explode) {
				const Vector2 hitPos = bullet->GetHitPosition(circle.center);
				effectManager_->SpawnHitEffect({ hitPos.x, kHitEffectHeight, hitPos.y });
			}

			SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");
			player->OnHit(bullet->GetPrePos());
		}
	}
}

void CollisionChecker::CheckPlayer(Player* player, DamageArea* area) {

	// 敵のエリアでなかったらor無敵時間なら判定しない(回避中は無敵でも、回避したことを知らせるために調べる)
	if (area->GetTeam() == Team::Player ||
		(player->IsInvincible() && !player->IsDodging()) ||
		!area->IsEnable()) {
		return;
	}

	if (area->IsDead() || !area->CanHit(player)) return;

	Circle circle = { player->GetRadius(), ToXZ(player->GetTransform().translate) };
	if (CheckCollision(circle, area->GetCollider())) {
		// 残る範囲攻撃は、同じ相手には間隔を空けて当たる(無敵が切れた後の回避でも間隔を空ける)
		if (!player->IsInvincible()) { area->RecordHit(player); }
		if (player->IsDodging()) {
			// 回避
			player->OnDodge();
		} else {
			// プレイヤーにヒット
			float hpBefore = player->GetHP();
			player->Hit(area->GetDamage(), circle.center);
			LogTaken(player, hpBefore, area->GetSource(), area->GetOwner());
			// 状態異常の蓄積
			ApplyStatus(player, area->GetStatusStack(), nullptr);
			HitStop::Request(HitStop::kPlayerHit);

			CameraShake::Start(camera_, CameraShake::kPlayerHit);
			effectManager_->SpawnHitEffect({ area->GetCollider().center.x, kHitEffectHeight, area->GetCollider().center.y });

			SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");
			player->OnHit(circle.center);
		}
	}
}

bool CollisionChecker::CheckEnemy(Enemy* enemy, Bullet* bullet, Player* player) {

	// 死亡演出中の敵・敵の弾は判定しない
	if (enemy->IsDead() || bullet->GetTeam() == Team::Enemy || bullet->IsDead() || !bullet->CanHit(enemy)) { return false; }

	Segment2D segment = { bullet->GetPrePos(), bullet->GetCollider().center };
	Circle circle = { enemy->GetRadius() + bullet->GetCollider().radius, ToXZ(enemy->GetTransform().translate) };

	if (!CheckCollision(segment, circle)) { return false; }

	{
		float enemyHpBefore = enemy->GetStatus().hp;
		const float damageRate = player->GetAttackModifier().GetDamageRate(enemy->IsBurning(), enemy->IsFrozen());
		enemy->Hit(bullet->GetDamage() * damageRate, bullet->GetPrePos(), bullet->GetKnockback());
		LogDealt(enemy, enemyHpBefore, bullet->GetData().source);

		// 減速効果
		if (bullet->GetData().traits.onHitEnemy.slow) {
			enemy->Slow();
		}
		// 状態異常の蓄積(炎上を持たない弾でも、パッシブの確率で燃えることがある)
		ApplyStatus(enemy, bullet->GetData().traits.onHitEnemy.GetStatusStack(), player);

		bullet->RecordHit(enemy); // 貫通弾は、この敵にはしばらく当たらない(別の敵にはすぐ当たる)
		bullet->Hit();
		bullet->OnHitAnything(effectManager_, damageAreaManager_);

		CameraShake::Start(camera_, CameraShake::kEnemyHit);
		// 爆発のエフェクトは OnHitAnything の中で出す(ここでも出すと2回になる)
		if (!bullet->GetData().traits.onHitAnything.explode) {
			const Vector2 hitPos = bullet->GetHitPosition(circle.center);
			effectManager_->SpawnHitEffect({ hitPos.x, kHitEffectHeight, hitPos.y });
		}

		SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");

		// ダメージを与えた時の効果
		// (この攻撃で倒したかは先に調べる。下の効果で倒したときは、効果の側が知らせる)
		const bool fromPassive = bullet->GetData().isFromPassive;
		const bool isKilled = enemy->IsDead();
		player->OnDealDamage(circle.center, fromPassive);
		if (isKilled) {
			// 撃破時効果
			player->OnEliminate(circle.center, fromPassive);
			HitStop::Request(HitStop::kEnemyKill);
		}
	}
	return true;
}

void CollisionChecker::SpreadVolt(Enemy* first, Bullet* bullet, Player* player, const std::vector<Enemy*>& enemies, const MapCheck* mapCheck) {
	const BulletData& data = bullet->GetData();
	if (!data.traits.onHitEnemy.volt) { return; }
	const Volt& volt = *data.traits.onHitEnemy.volt;

	std::vector<Enemy*> hitEnemies = { first };
	std::vector<Vector3> path = { first->GetTransform().translate };
	for (int i = 0; i < volt.count; ++i) {
		// まだ伝わっていない、いちばん近い敵(壁の向こうには伝わらない)
		const Vector2 from = ToXZ(path.back());
		Enemy* next = nullptr;
		float nearest = volt.range;
		for (Enemy* enemy : enemies) {
			if (enemy->IsDead() || !enemy->IsCollidable()) { continue; }
			if (std::find(hitEnemies.begin(), hitEnemies.end(), enemy) != hitEnemies.end()) { continue; }
			const Vector2 to = ToXZ(enemy->GetTransform().translate);
			// 大きい敵にも届くよう、敵の端までの距離で見る
			const float distance = Length(to - from) - enemy->GetRadius();
			if (distance > nearest || mapCheck->LineHitWall(from, to) <= 1.0f) { continue; }
			nearest = distance;
			next = enemy;
		}
		if (!next) { break; }
		hitEnemies.push_back(next);
		path.push_back(next->GetTransform().translate);

		const float hpBefore = next->GetStatus().hp;
		const float damageRate = player->GetAttackModifier().GetDamageRate(next->IsBurning(), next->IsFrozen());
		next->Hit(data.damage * volt.damage * damageRate, from, 0.0f);
		LogDealt(next, hpBefore, data.source + "(電撃)");

		const Vector2 hitPos = ToXZ(path.back());
		const bool isKilled = next->IsDead();
		player->OnDealDamage(hitPos, data.isFromPassive);
		if (isKilled) {
			player->OnEliminate(hitPos, data.isFromPassive);
			HitStop::Request(HitStop::kEnemyKill);
		}
	}
	if (path.size() > 1) { effectManager_->SpawnLightningEffect(path, data.color); }
}

void CollisionChecker::CheckEraseBullet(Bullet* eraser, Bullet* other) {
	EraseBullet& erase = *eraser->GetData().traits.around.eraseBullet;
	if (erase.current >= erase.count) { return; }
	if (eraser->GetTeam() == other->GetTeam() || other->IsDead() || other->IsBeam()) { return; }

	const Segment2D segment = { other->GetPrePos(), other->GetCollider().center };
	const Circle circle = { eraser->GetCollider().radius + other->GetCollider().radius, eraser->GetCollider().center };
	if (!CheckCollision(segment, circle)) { return; }
	other->Erase();
	++erase.current;
	if (erase.vanish && erase.current >= erase.count) { eraser->Erase(); }
}

void CollisionChecker::PullEnemy(Enemy* enemy, Bullet* bullet, const MapCheck* mapCheck) {
	if (bullet->GetTeam() != Team::Player || enemy->IsDead() || enemy->IsAppearing() || !enemy->IsCollidable()) { return; }
	const Pull& pull = *bullet->GetData().traits.around.pull;

	Vector2 pos = ToXZ(enemy->GetTransform().translate);
	const Vector2 toCenter = bullet->GetCollider().center - pos;
	const float distance = Length(toCenter);
	if (distance > pull.radius || distance <= 0.0001f) { return; }

	float speed = pull.speed;
	switch (enemy->GetRank()) {
	case EnemyRank::Elite: speed *= kPullRateElite; break;
	case EnemyRank::Boss:  speed *= kPullRateBoss; break;
	default: break;
	}
	// 中心を通り過ぎない
	const Vector2 move = toCenter / distance * (std::min)(speed * GameContext::GetInstance().GetDeltatime(), distance);

	// 壁と、飛べない敵は穴の手前で止まる
	pos.x += move.x;
	mapCheck->ResolveCollisionX(pos, enemy->GetRadius(), enemy->CanFly());
	pos.y += move.y;
	mapCheck->ResolveCollisionY(pos, enemy->GetRadius(), enemy->CanFly());
	enemy->SetPosition(pos);
}

void CollisionChecker::CheckEnemy(Enemy* enemy, DamageArea* area, Player* player) {

	// 死亡演出中の敵・敵のエリアは判定しない
	if (enemy->IsDead() || area->GetTeam() == Team::Enemy || !area->IsEnable() || !area->CanHit(enemy)) { return; }

	Circle circle = { enemy->GetRadius(), ToXZ(enemy->GetTransform().translate) };

	if (CheckCollision(circle, area->GetCollider())) {
		// 残る範囲攻撃は、同じ相手には間隔を空けて当たる
		area->RecordHit(enemy);
		float enemyHpBefore = enemy->GetStatus().hp;
		const float damageRate = player->GetAttackModifier().GetDamageRate(enemy->IsBurning(), enemy->IsFrozen());
		enemy->Hit(area->GetDamage() * damageRate, circle.center, 0);
		LogDealt(enemy, enemyHpBefore, area->GetSource());
		// 状態異常の蓄積
		ApplyStatus(enemy, area->GetStatusStack(), player);

		CameraShake::Start(camera_, CameraShake::kEnemyHit);

		effectManager_->SpawnHitEffect({ circle.center.x, kHitEffectHeight, circle.center.y });

		SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");

		// ダメージを与えた時の効果
		const bool fromPassive = area->IsFromPassive();
		const bool isKilled = enemy->IsDead();
		player->OnDealDamage(circle.center, fromPassive);
		if (isKilled) {
			// 撃破時効果
			player->OnEliminate(circle.center, fromPassive);
			HitStop::Request(HitStop::kEnemyKill);
		}
	}
}

void CollisionChecker::CheckContactDamage(Player* player, Enemy* enemy) {

	// 判定しない条件(死亡演出中・凍っている敵は接触ダメージを与えない)
	if (player->IsInvincible() || enemy->IsDead() || enemy->IsFrozen()) {
		return;
	}

	Segment2D segment = {
		ToXZ(player->GetPrePos()),
		ToXZ(player->GetTransform().translate)
	};

	Circle circle = {
		player->GetRadius() + enemy->GetRadius(),
		ToXZ(enemy->GetTransform().translate)
	};

	if (CheckCollision(segment, circle)) {
		float hpBefore = player->GetHP();
		player->Hit(enemy->GetStatus().traits.contactDamage->damage, ToXZ(enemy->GetPrePos()));
		LogTaken(player, hpBefore, enemy->GetLogName() + "(接触)", enemy->GetLogName());
		HitStop::Request(HitStop::kPlayerHit);

		CameraShake::Start(camera_, CameraShake::kPlayerContactHit);
		effectManager_->SpawnHitEffect(player->GetTransform().translate);
		SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");
	}
}

void CollisionChecker::CheckPush(Character* characterA, Character* characterB, MapCheck* mapCheck) {
	Circle circleA = { characterA->GetRadius(), ToXZ(characterA->GetTransform().translate) };
	Circle circleB = { characterB->GetRadius(), ToXZ(characterB->GetTransform().translate) };

	// 衝突していなかったら終了
	if (!CheckCollision(circleA, circleB)) { return; }

	Vector2 distance = circleA.center - circleB.center;
	float length = Length(distance);
	if (length < 0.001f) {
		// 同じ位置の場合
		distance = { 1,0 };
	}

	// 重なり量
	float penetration = circleA.radius + circleB.radius - length;

	// 押す
	Vector2 push = Normalize(distance);

	float totalWeight = characterA->GetWeight() + characterB->GetWeight();
	float pushA = characterB->GetWeight() / totalWeight;
	float pushB = characterA->GetWeight() / totalWeight;
	Vector2 pushedA = circleA.center + push * penetration * pushA * kPushRate;
	Vector2 pushedB = circleB.center - push * penetration * pushB * kPushRate;

	// マップとの判定で修正
	mapCheck->ResolveCollisionX(pushedA, circleA.radius, characterA->CanFly());
	mapCheck->ResolveCollisionY(pushedA, circleA.radius, characterA->CanFly());
	mapCheck->ResolveCollisionX(pushedB, circleB.radius, characterB->CanFly());
	mapCheck->ResolveCollisionY(pushedB, circleB.radius, characterB->CanFly());

	// 適用
	if (Length(pushedA - circleA.center) < maxDistance) {
		characterA->SetPosition(pushedA);
	}
	if (Length(pushedB - circleB.center) < maxDistance) {
		characterB->SetPosition(pushedB);
	}
}