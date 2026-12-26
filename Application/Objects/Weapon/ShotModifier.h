#pragma once
#include "Data/DataField.h"
#include "Objects/Weapon/WeaponStatus.h"

/// <summary>
/// 撃つ攻撃の補正(パッシブが書き足し、武器とパッシブの弾の両方に掛かる)
/// </summary>
struct ShotModifier {
	float damageRate = 1.0f;	// 威力の倍率
	float sizeRate = 1.0f;		// 弾・爆発・範囲攻撃の大きさの倍率
	float coolTimeRate = 1.0f;	// 撃つ間隔の倍率(小さいほど速い。溜める時間にも掛かる)
	float reloadRate = 1.0f;	// リロード時間の倍率(小さいほど速い)
	int extraShots = 0;			// 一度に撃つ数を増やす
	int pierce = 0;				// 貫通できる回数を増やす
	int ricochet = 0;			// 壁で跳ね返る回数を増やす

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "damageRate", "威力の倍率", 0.0f, 10.0f, 0.01f, true }, self.damageRate);
		f(DataField{ "sizeRate", "弾や爆発の大きさの倍率", 0.1f, 10.0f, 0.01f, true }, self.sizeRate);
		f(DataField{ "coolTimeRate", "撃つ間隔の倍率", 0.05f, 5.0f, 0.01f, true }, self.coolTimeRate);
		f(DataField{ "reloadRate", "リロード時間の倍率", 0.05f, 5.0f, 0.01f, true }, self.reloadRate);
		f(DataField{ "extraShots", "一度に撃つ数を増やす", 0.0f, 20.0f, 0.05f }, self.extraShots);
		f(DataField{ "pierce", "貫通の回数を増やす", 0.0f, 50.0f, 0.05f }, self.pierce);
		f(DataField{ "ricochet", "壁で跳ね返る回数を増やす", 0.0f, 50.0f, 0.05f }, self.ricochet);
	}

	// 別の補正を重ねる(倍率は掛け、数は足す)
	void Add(const ShotModifier& other) {
		damageRate *= other.damageRate;
		sizeRate *= other.sizeRate;
		coolTimeRate *= other.coolTimeRate;
		reloadRate *= other.reloadRate;
		extraShots += other.extraShots;
		pierce += other.pierce;
		ricochet += other.ricochet;
	}

	// 弾1発に反映する(撃つ間隔・リロード・撃つ数は武器の側で使う)
	void ApplyTo(BulletData& bullet) const {
		bullet.damage *= damageRate;
		bullet.radius *= sizeRate;
		if (auto& explode = bullet.traits.onHitAnything.explode) {
			explode->damage *= damageRate;
			explode->radius *= sizeRate;
		}
		if (pierce > 0) {
			auto& piercing = bullet.traits.onHitEnemy.piercing;
			if (!piercing) { piercing = Piercing{ .count = 0 }; }
			piercing->count += pierce;
		}
		if (ricochet > 0) {
			auto& bounce = bullet.traits.onHitWall.ricochet;
			if (!bounce) { bounce = Ricochet{ .count = 0, .onHitEnemy = false, .toEnemy = false }; }
			bounce->count += ricochet;
		}
	}
};
