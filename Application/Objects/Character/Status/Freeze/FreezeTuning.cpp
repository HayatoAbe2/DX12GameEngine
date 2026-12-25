#include "FreezeTuning.h"
#include "Tuning/TuningParams.h"

FreezeTuning& FreezeTuning::Get() {
	static FreezeTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Status/Freeze";
		p.SetGroupLabel(g, "状態異常: 凍結");
		t.stack.Bind(g, 0.1f);
		p.Bind(g, "minSpeedRate", "凍る直前の移動の速さ(倍率)", &t.minSpeedRate);
		return true;
		}();
	(void)registered;
	return t;
}
