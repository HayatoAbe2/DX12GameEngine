#include "CharacterTuning.h"
#include "Tuning/TuningParams.h"

CharacterTuning& CharacterTuning::Get() {
	static CharacterTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Character";
		p.SetGroupLabel(g, "キャラクター共通");
		p.Bind(g, "fallSpeed", "穴に落ちる速さ(1フレームあたり)", &t.fallSpeed);
		p.Bind(g, "fallTime", "落下が終わるまでの時間(秒)", &t.fallTime);
		return true;
		}();
	(void)registered;
	return t;
}
