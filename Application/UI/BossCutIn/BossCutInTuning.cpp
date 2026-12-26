#include "BossCutInTuning.h"
#include "Tuning/TuningParams.h"

BossCutInTuning& BossCutInTuning::Get() {
	static BossCutInTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "BossCutIn";
		p.SetGroupLabel(g, "ボスのカットイン");
		p.Bind(g, "holdTime", "見せる時間(秒)", &t.holdTime);
		p.Bind(g, "cameraYaw", "カメラの向き(度。180で正面)", &t.cameraYaw, 1.0f);
		p.Bind(g, "cameraPitch", "カメラの見下ろす角度(度)", &t.cameraPitch, 1.0f);
		p.Bind(g, "cameraDistance", "カメラの距離(半径の倍率)", &t.cameraDistance, 0.05f);
		p.Bind(g, "lookHeight", "カメラが見る高さ(半径の倍率)", &t.lookHeight, 0.05f);
		return true;
		}();
	(void)registered;
	return t;
}
