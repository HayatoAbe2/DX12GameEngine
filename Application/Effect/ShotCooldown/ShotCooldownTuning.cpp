#include "ShotCooldownTuning.h"
#include "Tuning/TuningParams.h"

ShotCooldownTuning& ShotCooldownTuning::Get() {
	static ShotCooldownTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "ShotCooldown";
		p.SetGroupLabel(g, "射撃間隔の表示");
		p.Bind(g, "showBar", "以前のバーを出す", &t.showBar);
		p.Bind(g, "showFootRing", "足元の輪を出す", &t.showFootRing);
		p.Bind(g, "showReticle", "照準の輪を出す", &t.showReticle);
		p.Bind(g, "showMuzzleGlow", "銃口の光を出す", &t.showMuzzleGlow);
		p.Bind(g, "showReadyFlash", "撃てるようになった知らせを出す", &t.showReadyFlash);
		p.Bind(g, "minCoolTime", "表示する最短の連射間隔(秒)", &t.minCoolTime);
		p.Bind(g, "footRingRadius", "足元の輪の半径", &t.footRingRadius);
		p.Bind(g, "footRingTrackAlpha", "足元の輪の空き部分の濃さ", &t.footRingTrackAlpha);
		p.Bind(g, "reticleRadius", "照準の輪の半径", &t.reticleRadius, 0.5f);
		p.Bind(g, "reticleGamepadDistance", "照準までの距離(コントローラー)", &t.reticleGamepadDistance, 1.0f);
		p.Bind(g, "muzzleGlowSize", "銃口の光の大きさ", &t.muzzleGlowSize);
		p.Bind(g, "readyFlashTime", "知らせの光の時間(秒)", &t.readyFlashTime);
		p.Bind(g, "readyFlashScale", "知らせの光の広がり(倍率)", &t.readyFlashScale);
		p.Bind(g, "readySoundVolume", "知らせの音の大きさ", &t.readySoundVolume);
		return true;
		}();
	(void)registered;
	return t;
}
