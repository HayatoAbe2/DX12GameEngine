#include "BulletManager.h"
#include "Map/MapCheck.h"
#include "Bullet.h"

void BulletManager::Update(MapCheck* mapCheck, EffectManager* effectManager, DamageAreaManager* damageAreaManager) {
	for (const auto& bullet : bullets_) {
			bullet->Update(mapCheck, effectManager, damageAreaManager);
	}
	// 消えた弾を取り除く(飛び散りなどの粒は particles_ に残る)
	std::erase_if(bullets_, [](const std::unique_ptr<Bullet>& bullet) { return bullet->IsDead(); });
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
