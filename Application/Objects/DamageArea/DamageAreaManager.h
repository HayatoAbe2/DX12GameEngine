#pragma once
#include "DamageArea.h"

class EffectManager;

/// <summary>
/// ダメージ範囲の管理
/// </summary>
class DamageAreaManager {
public:
	// effectManager: 判定が出たときの爆発のエフェクト用
	void Update(EffectManager* effectManager);
	// 予告の輪
	void Draw();
	// 全て消す(部屋の移動時など)
	void Reset();

	// エリア追加
	void AddArea(DamageAreaParam param, Team team);
	std::vector<DamageArea*> GetAreas() {
		std::vector<DamageArea*> result;
		for (auto& a : areas_) {
			result.push_back(a.get());
		}
		return result;
	};

private:
	std::vector<std::unique_ptr<DamageArea>> areas_;
};
