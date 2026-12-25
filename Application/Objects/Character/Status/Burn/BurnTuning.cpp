#include "BurnTuning.h"
#include "Tuning/TuningParams.h"

BurnTuning& BurnTuning::Get() {
	static BurnTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Status/Burn";
		p.SetGroupLabel(g, "状態異常: 炎上");
		t.stack.Bind(g, 1.0f);
		p.Bind(g, "interval", "ダメージの間隔(秒)", &t.interval);
		p.Bind(g, "damage", "1回のダメージ", &t.damage, 0.1f);
		return true;
		}();
	(void)registered;
	return t;
}
