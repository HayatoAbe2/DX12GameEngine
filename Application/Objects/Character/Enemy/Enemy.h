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

	// 格(状態異常の発動に必要な量が変わる)
	void SetRank(EnemyRank rank) { rank_ = rank; }
	EnemyRank GetRank() const { return rank_; }
	// 状態異常のアイコン(出現し終わるまでは出さない)
	void DrawStatusUI() override;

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

	// プレイヤー(Update の間だけ使う)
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

	// 格
	EnemyRank rank_ = EnemyRank::Normal;
	// 状態異常
	StatusTarget GetStatusTarget() const override;
	void TakeStatusDamage(float damage, const std::string& source) override;

	// 出現しおわるまでの時間(EnemyTuning の appearTime を生成時に受け取る)
	Timer appierTimer_;
	float appearTime_ = 0.0f;
	static constexpr float kAppearSinkDepth = 1.5f;	// 出現し始めのときの、床からの深さ


	// 穴に落ちて消えた
	bool hasFallen_ = false;
};
