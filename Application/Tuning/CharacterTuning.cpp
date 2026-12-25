#include "CharacterTuning.h"
#include "TuningParams.h"

PlayerTuning& PlayerTuning::Get() {
	static PlayerTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Player";
		p.Bind(g, "maxHp", &t.maxHp, 1.0f);
		p.Bind(g, "radius", &t.radius);
		p.Bind(g, "weight", &t.weight, 0.1f);
		p.Bind(g, "moveSpeed", &t.moveSpeed, 0.1f);
		p.Bind(g, "interactRadius", &t.interactRadius);

		p.Bind(g, "dodgeDuration", &t.dodgeDuration);
		p.Bind(g, "dodgeDistance", &t.dodgeDistance);
		p.Bind(g, "dodgeInvincibleTime", &t.dodgeInvincibleTime);
		p.Bind(g, "rollAnimTime", &t.rollAnimTime);
		p.Bind(g, "dodgeCooldown", &t.dodgeCooldown);

		p.Bind(g, "stunTime", &t.stunTime);
		p.Bind(g, "invincibleAfterStun", &t.invincibleAfterStun);
		p.Bind(g, "knockbackSpeed", &t.knockbackSpeed, 0.1f);
		p.Bind(g, "hitFlashTime", &t.hitFlashTime);

		p.Bind(g, "fallDamageRate", &t.fallDamageRate, 0.005f);
		p.Bind(g, "invincibleAfterFall", &t.invincibleAfterFall);

		p.Bind(g, "autoAimEnabled", &t.autoAimEnabled);
		p.Bind(g, "autoAimAngle", &t.autoAimAngle, 0.5f);
		p.Bind(g, "autoAimRange", &t.autoAimRange, 0.1f);

		p.Bind(g, "weaponHoldDistance", &t.weaponHoldDistance);
		p.Bind(g, "weaponHoldHeight", &t.weaponHoldHeight);
		return true;
		}();
	(void)registered;
	return t;
}

EnemyTuning& EnemyTuning::Get() {
	static EnemyTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Enemy";
		p.Bind(g, "weight", &t.weight, 0.1f);
		p.Bind(g, "appearTime", &t.appearTime);

		p.Bind(g, "hitFlashTime", &t.hitFlashTime);
		p.Bind(g, "stunBaseFrames", &t.stunBaseFrames, 0.1f);
		p.Bind(g, "slowSpeedRate", &t.slowSpeedRate);
		p.Bind(g, "slowTime", &t.slowTime);

		p.Bind(g, "idleMoveSpeedRate", &t.idleMoveSpeedRate);
		p.Bind(g, "idleMoveTimeMin", &t.idleMoveTimeMin);
		p.Bind(g, "idleMoveTimeMax", &t.idleMoveTimeMax);
		p.Bind(g, "idleStopTimeMin", &t.idleStopTimeMin);
		p.Bind(g, "idleStopTimeMax", &t.idleStopTimeMax);

		p.Bind(g, "approachTurnIntervalMin", &t.approachTurnIntervalMin, 0.005f);
		p.Bind(g, "approachTurnIntervalMax", &t.approachTurnIntervalMax, 0.005f);

		p.Bind(g, "attackWindupTime", &t.attackWindupTime);
		p.Bind(g, "attackWindupScale", &t.attackWindupScale);
		p.Bind(g, "attackMoveIntervalMin", &t.attackMoveIntervalMin);
		p.Bind(g, "attackMoveIntervalMax", &t.attackMoveIntervalMax);
		return true;
		}();
	(void)registered;
	return t;
}

CharacterTuning& CharacterTuning::Get() {
	static CharacterTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Character";
		p.Bind(g, "fallSpeed", &t.fallSpeed);
		p.Bind(g, "fallTime", &t.fallTime);
		return true;
		}();
	(void)registered;
	return t;
}

StatusTuning& StatusTuning::Get() {
	static StatusTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Status";
		p.Bind(g, "burnThresholdNormal", &t.burnThresholdNormal, 1.0f);
		p.Bind(g, "burnThresholdElite", &t.burnThresholdElite, 1.0f);
		p.Bind(g, "burnThresholdBoss", &t.burnThresholdBoss, 1.0f);
		p.Bind(g, "burnDecayDelay", &t.burnDecayDelay);
		p.Bind(g, "burnDecaySpeed", &t.burnDecaySpeed, 0.1f);
		p.Bind(g, "burnDuration", &t.burnDuration);
		p.Bind(g, "burnInterval", &t.burnInterval);
		p.Bind(g, "burnDamage", &t.burnDamage, 0.1f);
		p.Bind(g, "igniteGemChance", &t.igniteGemChance, 0.01f);

		p.Bind(g, "freezeThresholdNormal", &t.freezeThresholdNormal, 0.1f);
		p.Bind(g, "freezeThresholdElite", &t.freezeThresholdElite, 0.1f);
		p.Bind(g, "freezeThresholdBoss", &t.freezeThresholdBoss, 0.1f);
		p.Bind(g, "freezeDecayDelay", &t.freezeDecayDelay);
		p.Bind(g, "freezeDecaySpeed", &t.freezeDecaySpeed);
		p.Bind(g, "freezeDuration", &t.freezeDuration);
		p.Bind(g, "freezeMinSpeedRate", &t.freezeMinSpeedRate);
		return true;
		}();
	(void)registered;
	return t;
}

CameraTuning& CameraTuning::Get() {
	static CameraTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "Camera";
		p.Bind(g, "characterPadding", &t.characterPadding, 0.1f);
		p.Bind(g, "screenMarginX", &t.screenMarginX);
		p.Bind(g, "screenMarginY", &t.screenMarginY);
		p.Bind(g, "maxScale", &t.maxScale);
		p.Bind(g, "followSpeed", &t.followSpeed, 0.1f);
		p.Bind(g, "zoomOutSpeed", &t.zoomOutSpeed, 0.1f);
		p.Bind(g, "zoomInSpeed", &t.zoomInSpeed, 0.1f);
		return true;
		}();
	(void)registered;
	return t;
}

ShotCooldownTuning& ShotCooldownTuning::Get() {
	static ShotCooldownTuning t;
	static const bool registered = [] {
		auto& p = TuningParams::Get();
		const char* g = "ShotCooldown";
		p.Bind(g, "showBar", &t.showBar);
		p.Bind(g, "showFootRing", &t.showFootRing);
		p.Bind(g, "showReticle", &t.showReticle);
		p.Bind(g, "showMuzzleGlow", &t.showMuzzleGlow);
		p.Bind(g, "showReadyFlash", &t.showReadyFlash);
		p.Bind(g, "minCoolTime", &t.minCoolTime);
		p.Bind(g, "footRingRadius", &t.footRingRadius);
		p.Bind(g, "footRingTrackAlpha", &t.footRingTrackAlpha);
		p.Bind(g, "reticleRadius", &t.reticleRadius, 0.5f);
		p.Bind(g, "reticleGamepadDistance", &t.reticleGamepadDistance, 1.0f);
		p.Bind(g, "muzzleGlowSize", &t.muzzleGlowSize);
		p.Bind(g, "readyFlashTime", &t.readyFlashTime);
		p.Bind(g, "readyFlashScale", &t.readyFlashScale);
		p.Bind(g, "readySoundVolume", &t.readySoundVolume);
		return true;
		}();
	(void)registered;
	return t;
}

void RegisterCharacterTuning() {
	PlayerTuning::Get();
	EnemyTuning::Get();
	CharacterTuning::Get();
	StatusTuning::Get();
	CameraTuning::Get();
	ShotCooldownTuning::Get();
}
