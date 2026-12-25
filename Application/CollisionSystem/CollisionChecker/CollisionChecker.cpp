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
#include "Tuning/CharacterTuning.h"
#include "RunRandom/RunRandom.h"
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

void CollisionChecker::AddBurnBuildup(Enemy* enemy, float buildup, const Player* player) {
	// 倒した・落ちている・燃えている敵には溜まらない(確率の抽選もしない)
	if (enemy->IsDead() || enemy->GetBurnStatus().IsBurning()) { return; }

	const BurnModifier modifier = player ? player->GetBurnModifier() : BurnModifier{};
	const StatusTuning& tuning = StatusTuning::Get();

	float amount = (std::max)(buildup, 0.0f) * modifier.buildupRate;
	// 確率で、通常の敵がちょうど燃える量を足す(強い敵はゲージが進むだけ)
	if (modifier.igniteChance > 0.0f &&
		RunRandom::Get().Float(RandomStream::AI, 0.0f, 1.0f) < modifier.igniteChance) {
		amount += tuning.burnThresholdNormal;
	}
	if (amount <= 0.0f) { return; }

	// 発動したときの値(発動した瞬間の値で固定する)
	BurnParam param;
	param.damage = tuning.burnDamage * modifier.damageRate;
	param.interval = tuning.burnInterval * modifier.intervalRate;
	param.duration = tuning.burnDuration * modifier.durationRate;
	enemy->AddBurnBuildup(amount, param);
}

void CollisionChecker::AddFreezeStack(Enemy* enemy, float stack) {
	if (enemy->AddFreezeStack(stack)) {
		effectManager_->SpawnFreezeEffect(enemy->GetTransform().translate, enemy->GetRadius());
	}
}

void CollisionChecker::CheckPlayer(Player* player, Bullet* bullet) {

	// 敵の弾でなかったらor無敵時間なら判定しない
	if (bullet->GetTeam() == Team::Player ||
		player->IsInvincible()) {
		return;
	}

	// 突き抜ける弾(ブーメラン)は、同じ相手に続けて当たらない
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
			HitStop::Request(HitStop::kPlayerHit);
			if (bullet->GetData().traits.move.boomerang) {
				bullet->RecordHit(player);
			}
			bullet->Hit();
			bullet->OnHitAnything(effectManager_, damageAreaManager_);

			CameraShake::Start(camera_, CameraShake::kPlayerHit);
			// 爆発のエフェクトは OnHitAnything の中で出す(ここでも出すと2回になる)
			if (!bullet->GetData().traits.onHitAnything.explode) {
				effectManager_->SpawnHitEffect({ bullet->GetCollider().center.x, kHitEffectHeight, bullet->GetCollider().center.y });
			}

			SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");
			player->OnHit(bullet->GetPrePos());
		}
	}
}

void CollisionChecker::CheckPlayer(Player* player, DamageArea* area) {

	// 敵のエリアでなかったらor無敵時間なら判定しない
	if (area->GetTeam() == Team::Player ||
		player->IsInvincible() ||
		!area->IsEnable()) {
		return;
	}

	if (area->IsDead() || !area->CanHit(player)) return;

	Circle circle = { player->GetRadius(), ToXZ(player->GetTransform().translate) };
	if (CheckCollision(circle, area->GetCollider())) {
		// 残る範囲攻撃は、同じ相手には間隔を空けて当たる(回避したときも間隔を空ける)
		area->RecordHit(player);
		if (player->IsDodging()) {
			// 回避
			player->OnDodge();
		} else {
			// プレイヤーにヒット
			float hpBefore = player->GetHP();
			player->Hit(area->GetDamage(), circle.center);
			LogTaken(player, hpBefore, area->GetSource(), area->GetOwner());
			HitStop::Request(HitStop::kPlayerHit);

			CameraShake::Start(camera_, CameraShake::kPlayerHit);
			effectManager_->SpawnHitEffect({ area->GetCollider().center.x, kHitEffectHeight, area->GetCollider().center.y });

			SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");
			player->OnHit(circle.center);
		}
	}
}

void CollisionChecker::CheckEnemy(Enemy* enemy, Bullet* bullet, Player* player) {

	// 死亡演出中の敵・敵の弾は判定しない
	if (enemy->IsDead() || bullet->GetTeam() == Team::Enemy || bullet->IsDead() || !bullet->CanHit(enemy)) { return; }

	Segment2D segment = { bullet->GetPrePos(), bullet->GetCollider().center };
	Circle circle = { enemy->GetRadius() + bullet->GetCollider().radius, ToXZ(enemy->GetTransform().translate) };

	if (CheckCollision(segment, circle)) {
		float enemyHpBefore = enemy->GetStatus().hp;
		enemy->Hit(bullet->GetDamage(), bullet->GetPrePos(), bullet->GetKnockback());
		LogDealt(enemy, enemyHpBefore, bullet->GetData().source);

		// 減速効果
		if (bullet->GetData().traits.onHitEnemy.slow) {
			enemy->Slow();
		}
		// 炎上の蓄積(炎上を持たない弾でも、パッシブの確率で燃えることがある)
		const auto& burn = bullet->GetData().traits.onHitEnemy.burn;
		AddBurnBuildup(enemy, burn ? burn->buildup : 0.0f, player);
		// 凍結のスタック
		if (const auto& freeze = bullet->GetData().traits.onHitEnemy.freeze) { AddFreezeStack(enemy, freeze->stack); }

		bullet->RecordHit(enemy); // 貫通弾は、この敵にはしばらく当たらない(別の敵にはすぐ当たる)
		bullet->Hit();
		bullet->OnHitAnything(effectManager_, damageAreaManager_);

		CameraShake::Start(camera_, CameraShake::kEnemyHit);
		// 爆発のエフェクトは OnHitAnything の中で出す(ここでも出すと2回になる)
		if (!bullet->GetData().traits.onHitAnything.explode) {
			effectManager_->SpawnHitEffect({ bullet->GetCollider().center.x, kHitEffectHeight, bullet->GetCollider().center.y });
		}

		SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");

		// ダメージを与えた時の効果
		player->OnDealDamage(circle.center);
		if (enemy->IsDead()) {
			// 撃破時効果
			player->OnEliminate(circle.center);
			HitStop::Request(HitStop::kEnemyKill);
		}
	}
}

void CollisionChecker::CheckEnemy(Enemy* enemy, DamageArea* area, Player* player) {

	// 死亡演出中の敵・敵のエリアは判定しない
	if (enemy->IsDead() || area->GetTeam() == Team::Enemy || !area->IsEnable() || !area->CanHit(enemy)) { return; }

	Circle circle = { enemy->GetRadius(), ToXZ(enemy->GetTransform().translate) };

	if (CheckCollision(circle, area->GetCollider())) {
		// 残る範囲攻撃は、同じ相手には間隔を空けて当たる
		area->RecordHit(enemy);
		float enemyHpBefore = enemy->GetStatus().hp;
		enemy->Hit(area->GetDamage(), circle.center, 0);
		LogDealt(enemy, enemyHpBefore, area->GetSource());
		// 炎上の蓄積
		AddBurnBuildup(enemy, area->GetBurnBuildup(), player);
		// 凍結のスタック
		AddFreezeStack(enemy, area->GetFreezeStack());

		CameraShake::Start(camera_, CameraShake::kEnemyHit);

		effectManager_->SpawnHitEffect({ circle.center.x, kHitEffectHeight, circle.center.y });

		SePlayer::Play(L"Resources/Sounds/SE/hit.mp3");

		// ダメージを与えた時の効果
		player->OnDealDamage(circle.center);
		if (enemy->IsDead()) {
			// 撃破時効果
			player->OnEliminate(circle.center);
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