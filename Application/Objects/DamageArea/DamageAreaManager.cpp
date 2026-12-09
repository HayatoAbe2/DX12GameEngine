#include "DamageAreaManager.h"
#include "Effect/EffectManager.h"

void DamageAreaManager::Update(EffectManager* effectManager) {
	// 更新
	for (auto& a : areas_) {
		a->Update();

		// 判定が出たときの爆発(置いた範囲攻撃)
		if (a->IsJustActivated() && a->IsExplodeOnActive() && effectManager) {
			const Circle circle = a->GetCollider();
			effectManager->SpawnExplodeEffect({ circle.center.x, 0.5f, circle.center.y }, circle.radius);
		}
	}

	// 削除
	std::erase_if(areas_, [](const std::unique_ptr<DamageArea>& a) {
		return a->IsDead();
		}
	);
}

void DamageAreaManager::Draw() {
	for (auto& a : areas_) {
		a->Draw();
	}
}

void DamageAreaManager::Reset() {
	areas_.clear();
}

void DamageAreaManager::AddArea(DamageAreaParam param, Team team) {
	areas_.push_back(std::make_unique<DamageArea>(param, team));
}
