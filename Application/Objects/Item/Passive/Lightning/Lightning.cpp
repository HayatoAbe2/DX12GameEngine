 #include "Lightning.h"
#include "RunLogger/RunLogger.h"
#include <algorithm>

Lightning::Lightning(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx) : Passive(std::move(sprite), std::move(description), ctx) {
}

void Lightning::OnDealDamage(const Vector2& pos) {
	Circle c1;
	c1.center = pos;
	c1.radius = 10.0f;
	for (auto& e : passiveCtx_.enemyManager->GetEnemies()) {
		Circle c2;
		c2.center = ToXZ(e->GetTransform().translate);
		c2.radius = e->GetRadius();

		if (CheckCollision(c1, c2) && !e->IsDead()) {
			float hpBefore = e->GetStatus().hp;
			e->Hit(1.0f, pos, 0.1f);
			RunLogger::Get().DealDamage(GetName(), hpBefore - (std::max)(e->GetStatus().hp, 0.0f));
		}
	}
}