#include "PlayerTuning.h"
#include "Tuning/TuningParams.h"

PlayerTuning& PlayerTuning::Get() {
	static PlayerTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Player";
		p.SetGroupLabel(g, "プレイヤー");
		p.Bind(g, "maxHp", "最大HP(フロア開始時)", &t.maxHp, 1.0f);
		p.Bind(g, "radius", "当たり判定の半径", &t.radius);
		p.Bind(g, "weight", "重さ(押し出されにくさ)", &t.weight, 0.1f);
		p.Bind(g, "moveSpeed", "移動の速さ", &t.moveSpeed, 0.1f);
		p.Bind(g, "interactRadius", "アイテムを拾える範囲", &t.interactRadius);

		p.Bind(g, "dodgeDuration", "回避にかかる時間(秒)", &t.dodgeDuration);
		p.Bind(g, "dodgeDistance", "回避で進む距離", &t.dodgeDistance);
		p.Bind(g, "dodgeInvincibleTime", "回避の無敵時間(秒)", &t.dodgeInvincibleTime);
		p.Bind(g, "rollAnimTime", "転がるアニメの長さ(秒)", &t.rollAnimTime);
		p.Bind(g, "dodgeCooldown", "次に回避できるまでの時間(秒)", &t.dodgeCooldown);

		p.Bind(g, "stunTime", "被弾で動けない時間(秒)", &t.stunTime);
		p.Bind(g, "invincibleAfterStun", "動けるようになった後の無敵時間(秒)", &t.invincibleAfterStun);
		p.Bind(g, "knockbackSpeed", "被弾で飛ばされる速さ", &t.knockbackSpeed, 0.1f);
		p.Bind(g, "hitFlashTime", "被弾で光る時間(秒)", &t.hitFlashTime);

		p.Bind(g, "fallDamageRate", "落下ダメージ(最大HPの割合)", &t.fallDamageRate, 0.005f);
		p.Bind(g, "invincibleAfterFall", "落下から戻った後の無敵時間(秒)", &t.invincibleAfterFall);

		p.Bind(g, "autoAimEnabled", "自動ターゲットを使う", &t.autoAimEnabled);
		p.Bind(g, "autoAimAngle", "自動ターゲットの角度(度)", &t.autoAimAngle, 0.5f);
		p.Bind(g, "autoAimRange", "自動ターゲットの距離", &t.autoAimRange, 0.1f);

		p.Bind(g, "weaponHoldDistance", "武器を持つ位置(前方への距離)", &t.weaponHoldDistance);
		p.Bind(g, "weaponHoldHeight", "武器を持つ高さ", &t.weaponHoldHeight);
		return true;
		}();
	(void)registered;
	return t;
}
