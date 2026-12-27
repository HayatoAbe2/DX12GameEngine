#include "EnemyTuning.h"
#include "Tuning/TuningParams.h"

EnemyTuning& EnemyTuning::Get() {
	static EnemyTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Enemy";
		p.SetGroupLabel(g, "敵(全種類共通)");
		p.Bind(g, "weight", "重さ(押し出されにくさ)", &t.weight, 0.1f);
		p.Bind(g, "appearTime", "出現にかかる時間(秒)", &t.appearTime);

		p.Bind(g, "hitFlashTime", "被弾で赤くなる時間(秒)", &t.hitFlashTime);
		p.Bind(g, "stunBaseFrames", "被弾で動けない時間(フレーム)", &t.stunBaseFrames, 0.1f);

		p.Bind(g, "idleMoveSpeedRate", "待機中に歩く速さ(通常の倍率)", &t.idleMoveSpeedRate);
		p.Bind(g, "idleMoveTimeMin", "待機中に歩く時間 最小(秒)", &t.idleMoveTimeMin);
		p.Bind(g, "idleMoveTimeMax", "待機中に歩く時間 最大(秒)", &t.idleMoveTimeMax);
		p.Bind(g, "idleStopTimeMin", "待機中に止まる時間 最小(秒)", &t.idleStopTimeMin);
		p.Bind(g, "idleStopTimeMax", "待機中に止まる時間 最大(秒)", &t.idleStopTimeMax);

		p.Bind(g, "approachTurnIntervalMin", "接近中に向きを変える間隔 最小(秒)", &t.approachTurnIntervalMin, 0.005f);
		p.Bind(g, "approachTurnIntervalMax", "接近中に向きを変える間隔 最大(秒)", &t.approachTurnIntervalMax, 0.005f);

		p.Bind(g, "attackWindupTime", "攻撃前の予備動作の時間(秒)", &t.attackWindupTime);
		p.Bind(g, "attackWindupScale", "予備動作で膨らむ大きさ(倍率)", &t.attackWindupScale);
		p.Bind(g, "firstAttackWaitRateMin", "最初の攻撃までの待ち時間 最小(通常の倍率。強敵・ボスは除く)", &t.firstAttackWaitRateMin);
		p.Bind(g, "firstAttackWaitRateMax", "最初の攻撃までの待ち時間 最大(通常の倍率。強敵・ボスは除く)", &t.firstAttackWaitRateMax);
		p.Bind(g, "attackMoveIntervalMin", "攻撃中に向きを変える間隔 最小(秒)", &t.attackMoveIntervalMin);
		p.Bind(g, "attackMoveIntervalMax", "攻撃中に向きを変える間隔 最大(秒)", &t.attackMoveIntervalMax);
		return true;
		}();
	(void)registered;
	return t;
}
