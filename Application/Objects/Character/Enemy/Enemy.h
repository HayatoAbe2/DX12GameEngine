#pragma once
#include "Objects/Weapon/Weapon.h"
#include "EnemyStatus.h"
#include "EnemyData.h"
#include "Objects/Bullet/BulletManager.h"
#include "Timer/Timer.h"
#include "GameCommon.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyActionState.h"
#include "Objects/Character/Character.h"
#include "Objects/Character/Enemy/EnemyAnimator.h"
#include "Objects/Character/Status/BurnStatus.h"
#include "Objects/Character/Status/FreezeStatus.h"
#include "UI/StatusIcon/StatusIconUI.h"

class Player;

// 敵の格(状態異常の発動に必要な量が変わる。出てきた部屋の種類で決まる)
enum class EnemyRank {
	Normal,	// 通常
	Elite,	// 強敵の部屋
	Boss,	// ボスの部屋
};

/// <summary>
/// 敵キャラ
/// </summary>
class Enemy final : public Character {
public:
	virtual ~Enemy() = default;
	Enemy(std::unique_ptr<Model> model, std::unique_ptr<Model> shadow,
		Vector3 pos, EnemyStatus status,
		std::vector<std::unique_ptr<Weapon>> rWeapons, WeaponSwitch weaponSwitch = {},
		EnemyAnimator::Animations animations = {},
		float attackFireTime = -1.0f); // 攻撃アニメーションの、弾に合わせる時間(アニメーション内の秒。負なら合わせない)

	/// <summary>
	/// 更新
	/// </summary>
	void Update(MapCheck* mapCheck, Player* player, BulletManager* bulletManager);

	// Update内関数
	void Stun(MapCheck* mapCheck);
	void OnStunEnd() override;
	void OnFallEnd() override;

	// 描画(不透明なモデル: 影・本体)
	void Draw();
	// 透明なものの描画(当たり判定の表示)。不透明なものをすべて描いた後に呼ぶ
	void DrawTransparent();
	// アウトライン用マスクの描画(OutlineMaskパス中に、Drawの後で呼ぶ)
	void DrawOutline();

	// 被ダメージ時
	void Hit(float damage, const Vector2& from, const float knockback);

	// 敵ごとの関数
	void Attack(BulletManager* bulletManager);

	// 攻撃状態の間、毎フレーム呼ぶ。弾が出るタイミングに合わせて攻撃アニメーションを先に再生し始める
	void UpdateAttackAnimation();
	// 攻撃をやり直すとき(攻撃状態に入るとき)に呼ぶ
	void ResetAttackAnimation() { attackAnimationStarted_ = false; }

	// 取り除ける
	bool IsRemovable() const { return isDead_ && !animator_.IsDying(); }
	// 穴に落ちて消えた
	bool HasFallen() const { return hasFallen_; }
	float moneyRate_ = 1.0f;
	// 倒したときに落とすお金の倍率(難易度による)
	void SetMoneyRate(float rate) { moneyRate_ = rate; }
	float GetMoneyRate() const { return moneyRate_; }
	// 練習用(チュートリアルのダミー)。倒してもお金・武器を落とさず、倒した数にも数えない
	void SetPractice(bool isPractice) { isPractice_ = isPractice; }
	bool IsPractice() const { return isPractice_; }
	bool isPractice_ = false;
	// 出現にかかる時間(秒)
	float GetAppearTime() const { return appearTime_; }

	EnemyStatus GetStatus() const { return status_; }

	void SetAttackDir(Vector2 dir) { attackDir_ = dir; }
	// 範囲攻撃を置く位置(XZ。プレイヤーの位置)
	void SetAttackTarget(const Vector2& target) { attackTarget_ = target; }
	void SetState(std::unique_ptr<EnemyActionState> state) { nextState_ = std::move(state); }
	bool IsAttacking() const { return isAttacking_; }
	Weapon* GetCurrentWeapon() { return currentWeapon_; }
	Timer& GetAttackTimer() { return attackCoolTimer_; }
	void Slow();

	// 格(状態異常の発動に必要な量が変わる)
	void SetRank(EnemyRank rank) { rank_ = rank; }
	EnemyRank GetRank() const { return rank_; }
	// 炎上を溜める(param: 発動したときの値)。このとき燃え始めたら true
	bool AddBurnBuildup(float amount, const BurnParam& param);
	// 炎上の発動に必要な量(格による)
	float GetBurnThreshold() const;
	const BurnStatus& GetBurnStatus() const { return burn_; }
	// 凍結のスタックを溜める。このとき凍ったら true
	bool AddFreezeStack(float amount);
	// 凍るのに必要なスタック数(格による)
	float GetFreezeThreshold() const;
	// 凍っているか(動けず、攻撃もできない)
	bool IsFrozen() const { return freeze_.IsFrozen(); }
	// 状態異常のアイコン(頭上)。UIの描画で呼ぶ
	void DrawStatusUI();

private:

	// 敵別ステータス
	EnemyStatus status_;

	// モデル
	std::unique_ptr<Model> model_ = nullptr;
	std::unique_ptr<Model> shadowModel_ = nullptr;
	// アニメーション
	EnemyAnimator animator_;
	static constexpr float kAnimationBlendTime = 0.1f;   // アニメーションの切り替えにかける時間
	void StartDeath();

	// 武器
	std::vector<std::unique_ptr<Weapon>> weapons_; // 複数ある場合
	Weapon* currentWeapon_ = nullptr;

	// 複数の武器の切り替え(一定回数攻撃したら次の武器へ)
	WeaponSwitch weaponSwitch_;
	int weaponIndex_ = 0;
	int remainingAttacks_ = 1;   // 今の武器で、あと何回攻撃するか
	int RollAttackCount() const;

	// 射撃クールダウン
	Timer attackCoolTimer_;

	// 攻撃方向
	Vector2 attackDir_;
	// 範囲攻撃を置く位置(XZ)
	Vector2 attackTarget_{};

	// プレイヤー
	Player* target_ = nullptr;

	// 発見範囲
	float searchRadius_ = 8.0f;

	// スタン時間
	Timer hitColorTimer_;

	// プレイヤーに近づく最小距離
	float minDistance_ = 10.0f;

	// 行動状態
	std::unique_ptr<EnemyActionState> currentState_ = nullptr;
	std::unique_ptr<EnemyActionState> nextState_ = nullptr;

	// 攻撃中
	bool isAttacking_ = false;
	// 次の弾に合わせた攻撃アニメーションを再生し始めたか
	bool attackAnimationStarted_ = false;

	Timer slowTimer_;

	// 格
	EnemyRank rank_ = EnemyRank::Normal;
	// 炎上
	BurnStatus burn_;
	StatusIconUI statusIcon_;
	std::unique_ptr<ParticleSystem> burnParticle_;	// 燃えている間の炎の粒(初めて燃えたときに作る)
	float burnEmitTimer_ = 0.0f;
	// 炎上の時間を進め、燃えるダメージを与える
	void UpdateBurn(Player* player);
	// 状態異常のダメージ(ノックバック・スタン・被弾アニメーションなし)
	void StatusDamage(float damage, Player* player, const std::string& source);
	static constexpr int kBurnParticleNum = 48;
	static constexpr float kBurnEmitInterval = 0.04f;	// 炎の粒を出す間隔(秒)
	static constexpr float kBurnParticleRiseMin = 1.5f;	// 昇る速さ(1秒あたり)
	static constexpr float kBurnParticleRiseMax = 3.0f;
	static constexpr float kBurnParticleSizeMin = 0.12f;
	static constexpr float kBurnParticleSizeMax = 0.25f;
	static constexpr int kBurnParticleLifeMin = 20;		// 寿命(フレーム)
	static constexpr int kBurnParticleLifeMax = 35;
	static constexpr float kBurnParticleHeight = 0.3f;	// 粒を出す高さ(足元から)
	static constexpr Vector4 kBurnParticleColor = { 1.0f, 0.45f, 0.1f, 1.0f };

	// 凍結
	FreezeStatus freeze_;
	bool isFreezeTinted_ = false;	// 凍結の色を付けているか(元に戻すため)
	// 凍結の時間を進める
	void UpdateFreeze();
	// 溜まり具合に合わせて体を青くする
	void UpdateFreezeTint();
	static constexpr Vector4 kFrozenColor = { 0.35f, 0.75f, 1.0f, 1.0f };	// 凍っている間の色(氷の色で塗る)
	static constexpr Vector4 kFreezeBuildupColor = { 0.55f, 0.76f, 1.0f, 1.0f };	// 凍る直前に、元の色へ掛ける青

	// 出現しおわるまでの時間(EnemyTuning の appearTime を生成時に受け取る)
	Timer appierTimer_;
	float appearTime_ = 0.0f;
	static constexpr float kAppearSinkDepth = 1.5f;	// 出現し始めのときの、床からの深さ


	// 穴に落ちて消えた
	bool hasFallen_ = false;
};
