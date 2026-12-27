#include "BulletManager.h"
#include "Map/MapCheck.h"
#include "Bullet.h"
#include <algorithm>
#include <iterator>

void BulletManager::Update(MapCheck* mapCheck, EffectManager* effectManager, DamageAreaManager* damageAreaManager,
	const Vector2& playerPosition, const std::vector<BulletTarget>& enemies) {
	for (const auto& bullet : bullets_) {
		bullet->Update(mapCheck, effectManager, damageAreaManager, playerPosition, enemies, splitBullets_);
	}
	// 消えた弾を取り除く(飛び散りなどの粒は particles_ に残る)
	std::erase_if(bullets_, [](const std::unique_ptr<Bullet>& bullet) { return bullet->IsDead(); });

	// 分裂した弾を足す(発射ではないので AddBullet は通さない。粒を出す先は元の弾から引き継いでいる)
	std::move(splitBullets_.begin(), splitBullets_.end(), std::back_inserter(bullets_));
	splitBullets_.clear();
}

void BulletManager::Draw() {
	particles_.Update();
	for (const auto& bullet : bullets_) {
		if (!bullet->IsDead()) {
			bullet->EmitBody();
		}
	}
	particles_.Draw();
}

void BulletManager::Reset() {
	bullets_.clear();
	particles_.Clear();
}

void BulletManager::AddBullet(std::unique_ptr<Bullet> newBullet) {
	newBullet->OnAdded(&particles_);
	bullets_.push_back(std::move(newBullet));
}

std::vector<Bullet*> BulletManager::GetBullets() {
	std::vector<Bullet*> bullets;
	for (const auto& bullet : bullets_) {
		bullets.push_back(bullet.get());
	}
	return bullets;
}
