#pragma once
#include "Objects/Item/World/WorldItem.h"

/// <summary>
/// 落ちているお金
/// </summary>
class WorldMoney : public WorldItem {
public:
	// 出現
	WorldMoney(Vector3 pos, int amount);

	void Update() override;
	void Draw() override;

	void OnPickup(Player* player) override;
private:
	int money_ = 0;

	// 出現時に跳ねる
	static constexpr float kHopTime = 0.35f;	// 跳ねている時間(この後吸い寄せ始める)
	static constexpr float kHopHeight = 0.8f;

	std::unique_ptr<Model> model_ = nullptr;
};


