#include "SlowTuning.h"
#include "Tuning/TuningParams.h"

SlowTuning& SlowTuning::Get() {
	static SlowTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Status/Slow";
		p.SetGroupLabel(g, "状態異常: 減速");
		p.Bind(g, "speedRate", "移動の速さ(倍率)", &t.speedRate);
		p.Bind(g, "duration", "減速する時間(秒)", &t.duration);
		return true;
		}();
	(void)registered;
	return t;
}
