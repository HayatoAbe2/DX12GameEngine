#include "CollisionSystem.h"
#include "Objects/Bullet/BulletManager.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/DamageArea/DamageAreaManager.h"
#include "Objects/Character/Enemy/EnemyManager/EnemyManager.h"
#include "Map/MapCheck.h"

CollisionSystem::CollisionSystem(EffectManager* effectManager, BulletManager* bulletManager,DamageAreaManager* damageAreaManager, EnemyManager* enemyManager, Camera* camera) :
	bulletManager_(bulletManager), damageAreaManager_(damageAreaManager), enemyManager_(enemyManager),
	collisionChecker_(std::make_unique<CollisionChecker>(effectManager, damageAreaManager, camera)) {
}

void CollisionSystem::Update(Player* player, MapCheck* mapCheck) {
	// 落下中などのキャラクターは当たり判定に参加しない
	const bool playerCollidable = player && player->IsCollidable();

	for (const auto& bullet : bulletManager_->GetBullets()) {
		// プレイヤーと敵弾
		if (playerCollidable) {
			collisionChecker_->CheckPlayer(player, bullet);
		}

		for (auto enemy : enemyManager_->GetEnemies()) {
			if (!enemy->IsCollidable()) { continue; }
			// 敵と自弾
			collisionChecker_->CheckEnemy(enemy, bullet, player);
		}
	}

	for (auto area : damageAreaManager_->GetAreas()) {
		// プレイヤーと敵弾
		if (playerCollidable) {
			collisionChecker_->CheckPlayer(player, area);
		}

		for (auto enemy : enemyManager_->GetEnemies()) {
			if (!enemy->IsCollidable()) { continue; }
			// 敵と自弾
			collisionChecker_->CheckEnemy(enemy, area, player);
		}
	}

	if (playerCollidable) {
		for (auto enemy : enemyManager_->GetEnemies()) {
			if (!enemy->IsCollidable()) { continue; }
			if (enemy->GetStatus().traits.contactDamage) {
				// 敵とプレイヤーの接触
				collisionChecker_->CheckContactDamage(player, enemy);
			}
		}
	}

	// キャラクター同士の押し出し処理(落下中のキャラクターは押し出さない・押し出されない)
	std::vector<Character*> characters;
	for (auto enemy : enemyManager_->GetEnemies()) {
		if (!enemy->IsCollidable()) { continue; }
		characters.push_back(enemy);
	}
	if (playerCollidable) {
		characters.push_back(player);
	}

	int kIterationCount = 4; // 反復回数
	for (int iteration = 0; iteration < kIterationCount; ++iteration) {
		// 全キャラクターの組み合わせを調べる
		for (size_t i = 0; i < characters.size(); ++i) {
			Character* characterA = characters[i];
			if (!characterA || characterA->IsDead() || characterA->IsInvincible()) {
				continue;
			}

			// Aより後ろのキャラクターだけを調べる
			for (size_t j = i + 1; j < characters.size(); ++j) {
				Character* characterB = characters[j];
				if (!characterB || characterB->IsDead() || characterB->IsInvincible() ||
					(characterA->CanFly() != characterB->CanFly())) { // 地上と空中では当たらない
					continue;
				}

				collisionChecker_->CheckPush(characterA, characterB, mapCheck);
			}
		}
	}
}