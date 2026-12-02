#pragma once
#include "GameCommon.h"
#include "Objects/Weapon/ShooterInfo/ShooterInfo.h"
#include "Timer/Timer.h"

enum class AreaPhase {
	Warning, // 警告表示 
	Active,
	Ended,

	Count
};

/// <summary>
/// 範囲攻撃パラメータ
/// </summary>
struct DamageAreaParam {
	Circle circle;
	Team team;

	float damage = 0;
	float delay = 0; // 判定が出るまでの時間
	float duration = 0;
	float hitInterval = 0.5f;

	// ログ用
	std::string source;	// 何による攻撃か
	std::string owner;	// 出したキャラ(敵の種類名)
};

/// <summary>
/// ダメージ範囲
/// </summary>
class DamageArea {
public:
	DamageArea(DamageAreaParam param, Team team);

	void Update();

	bool IsEnable() const { return phase_ == AreaPhase::Active; }
	Circle GetCollider() const { return param_.circle; }
	float GetDamage() const { return param_.damage; }
	Team GetTeam() const { return team_; };
	const std::string& GetSource() const { return param_.source; }
	const std::string& GetOwner() const { return param_.owner; }
	bool IsDead() const { return isDead_; }

private:
	DamageAreaParam param_;
	Team team_;

	// 現在フェーズ
	AreaPhase phase_ = AreaPhase::Warning;
	bool isDead_ = false;

	// 各フェーズタイマー
	Timer timer_;
};

