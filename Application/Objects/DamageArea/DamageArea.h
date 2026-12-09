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
	float hitInterval = 0.5f; // 判定が出ている間、同じ相手に続けて当たるまでの間隔(秒)

	// 見た目
	bool showWarning = false;		// 判定が出るまで、予告の輪を出す
	bool explodeOnActive = false;	// 判定が出たときに爆発のエフェクトを出す(弾の爆発は弾の側で出すので false)
	Vector4 color = { 1.0f, 0.3f, 0.2f, 1.0f }; // 予告の輪の色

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
	// 予告の輪
	void Draw();

	bool IsEnable() const { return phase_ == AreaPhase::Active; }
	// このフレームで判定が出始めたか
	bool IsJustActivated() const { return isJustActivated_; }
	bool IsExplodeOnActive() const { return param_.explodeOnActive; }
	Circle GetCollider() const { return param_.circle; }
	float GetDamage() const { return param_.damage; }
	Team GetTeam() const { return team_; };
	const std::string& GetSource() const { return param_.source; }
	const std::string& GetOwner() const { return param_.owner; }
	bool IsDead() const { return isDead_; }

	// この相手に当たれるか(判定が出ている間は、同じ相手には hitInterval を空けないと当たらない)
	bool CanHit(const void* target) const;
	// 当たった相手を記録する
	void RecordHit(const void* target);

private:
	// 予告の輪を作る
	void CreateWarningRings();
	// 予告の輪の見た目を、残り時間に合わせる
	void UpdateWarningRings();

	DamageAreaParam param_;
	Team team_;

	// 現在フェーズ
	AreaPhase phase_ = AreaPhase::Warning;
	bool isDead_ = false;
	bool isJustActivated_ = false;

	// 各フェーズタイマー
	Timer timer_;

	// 当たった相手と、次に当たれるまでの残り時間(秒)。相手のアドレスは比べるだけで、中身には触らない
	struct HitRecord {
		const void* target;
		float remaining;
	};
	std::vector<HitRecord> hitRecords_;

	// 予告の輪(範囲の外周と、判定が出るまでに外周まで広がる輪)
	std::unique_ptr<Primitive> outerRing_;
	std::unique_ptr<Primitive> fillRing_;
	static constexpr float kRingHeight = 0.05f;		// 床から少し浮かせる
	static constexpr float kOuterRingAlpha = 0.8f;	// 外周の濃さ
	static constexpr float kFillRingAlpha = 0.5f;	// 広がる輪の濃さ
};
