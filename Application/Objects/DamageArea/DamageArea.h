#pragma once
#include "GameCommon.h"
#include "Objects/Character/Status/StatusStack.h"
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
	Vector4 color = { 1.0f, 0.3f, 0.2f, 1.0f }; // 予告の輪・弓なりの弾の色

	// 弓なりに飛ぶ弾(判定が出るまでの間、lobStart から着弾点まで放物線で飛ばす。見た目だけ)
	bool showLob = false;
	Vector3 lobStart{};		// 飛び始め(銃口)
	float lobHeight = 0.0f;	// 放物線のいちばん高いところ
	float lobRadius = 0.3f;	// 弾の大きさ(半径)

	// 当たったときに溜める状態異常
	StatusStack statusStack;

	// ログ用
	std::string source;	// 何による攻撃か
	std::string owner;	// 出したキャラ(敵の種類名)

	// パッシブの効果で出たか(パッシブが連鎖するかの判断に使う)
	bool isFromPassive = false;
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
	const StatusStack& GetStatusStack() const { return param_.statusStack; }
	Team GetTeam() const { return team_; };
	const std::string& GetSource() const { return param_.source; }
	const std::string& GetOwner() const { return param_.owner; }
	bool IsFromPassive() const { return param_.isFromPassive; }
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
	// 判定が出るまでの進み具合(0 → 1)
	float WarningProgress() const;
	// 弓なりの弾の今の位置
	Vector3 LobPosition() const;
	// 弓なりの弾(光の玉と尾)を出す
	void EmitLob();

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

	// 弓なりの弾(弾と同じ、光の玉 + 尾)
	std::unique_ptr<ParticleSystem> lobParticle_;
	Vector3 lobTrailPrev_{};	// 前回尾を出した位置
	bool hasLobTrailPrev_ = false;
	static constexpr float kLobLandHeight = 0.5f;		// 着弾点の高さ(爆発と同じ)
	static constexpr int kLobParticleNum = 64;
	static constexpr float kLobGlowScale = 6.5f;		// 外側のぼんやりした光(半径に対する大きさ。弾と同じ)
	static constexpr float kLobCoreScale = 4.0f;		// 中心の明るい玉
	static constexpr float kLobCoreWhiteness = 0.65f;	// 中心をどれだけ白に寄せるか
	static constexpr float kLobTrailScale = 3.2f;		// 尾の大きさ
	static constexpr int kLobTrailLifeTime = 10;		// 尾が残るフレーム数
	static constexpr int kLobMaxTrailPerFrame = 4;		// 1フレームに出す尾の最大数
};
