#pragma once
#include "Objects/Item/World/WorldItem.h"

/// <summary>
/// 落ちている回復アイテム(部屋の報酬としてだけ出る。敵からは落ちない)
/// 取ると最大HPの kHealRewardRate(RoomData.h) の割合だけ回復する
/// </summary>
class WorldHeal : public WorldItem {
public:
	// 出現
	WorldHeal(Vector3 pos);

	void Update() override;
	void Draw() override;

	void OnPickup(Player* player) override;
private:
	// 出現時に跳ねる(お金と同じ)
	static constexpr float kHopTime = 0.35f;	// 跳ねている時間(この後吸い寄せ始める)
	static constexpr float kHopHeight = 0.8f;
	static constexpr float kBaseHeight = 0.5f;	// 浮いている高さ
	static constexpr float kRotateSpeed = 0.05f;	// 1フレームに回る角度(ラジアン)

	std::unique_ptr<Model> model_ = nullptr;
};
