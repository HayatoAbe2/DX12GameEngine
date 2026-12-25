#include "CameraTuning.h"
#include "Tuning/TuningParams.h"

CameraTuning& CameraTuning::Get() {
	static CameraTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Camera";
		p.SetGroupLabel(g, "戦闘カメラ");
		p.Bind(g, "characterPadding", "キャラの周りの余裕", &t.characterPadding, 0.1f);
		p.Bind(g, "screenMarginX", "収める範囲 横(画面の割合)", &t.screenMarginX);
		p.Bind(g, "screenMarginY", "収める範囲 縦(画面の割合)", &t.screenMarginY);
		p.Bind(g, "maxScale", "いちばん引いたときの距離(倍率)", &t.maxScale);
		p.Bind(g, "followSpeed", "追いかける速さ", &t.followSpeed, 0.1f);
		p.Bind(g, "zoomOutSpeed", "引く速さ", &t.zoomOutSpeed, 0.1f);
		p.Bind(g, "zoomInSpeed", "寄る速さ", &t.zoomInSpeed, 0.1f);
		return true;
		}();
	(void)registered;
	return t;
}
