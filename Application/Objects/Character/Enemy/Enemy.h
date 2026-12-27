#pragma once
#include "EnemyStatus.h"
#include "EnemyData.h"
#include "Objects/Bullet/BulletManager.h"
#include "Timer/Timer.h"
#include "GameCommon.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyActionState.h"
#include "Objects/Character/Character.h"
#include "Objects/Character/Enemy/EnemyAnimator.h"
#include "Objects/Attack/AttackRunner.h"
#include "Objects/Attack/AttackSelector.h"
#include <cstdint>
#include <functional>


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
	void Attack();

	// 使う攻撃を決める(HPが減ると次の段階へ進む)。damageRate: ダメージの倍率(難易度用)
	void SetAttackPhases(const std::vector<AttackPhase>& phases, float damageRate);
	// 攻撃の段階が変わるHPの割合(最初の段階は含まない)
	std::vector<float> GetPhaseHpRates() const { return attackSelector_.GetPhaseHpRates(); }
	// 残りHPの割合を変える(エディタで、途中の段階を試す用)
	void SetHpRate(float rate) { status_.hp = maxHp_ * rate; }
	// 攻撃を実行している間 true
	bool IsRunningAttack() const { return attackRunner_.IsRunning(); }
	// 実行中の攻撃を進める。終わったら次の攻撃までの待ち時間に入る
	void UpdateRunningAttack(const Vector2& target, BulletManager* bulletManager);
	// 攻撃の手段を持っているか
	bool CanAttack() const { return attackSelector_.GetAttack() != nullptr; }
	// 攻撃状態に入ったときに、撃つまでの待ち時間を始める(壁越しで中断していたら、残り時間の続きから)
	void StartAttackWait();
	// 予備動作中・攻撃中の移動速度(通常の何倍か)
	float GetAttackMoveRate() const;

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

	// 敵を召喚する処理(引数は召喚する敵自身と、召喚の設定。1体でも出せたら true)
	using SummonFunc = std::function<bool(const Enemy&, const SummonShape&)>;
	void SetSummonFunc(SummonFunc summon) { summon_ = std::move(summon); }
	// 1体ごとに違う番号(0は使わない)
	void SetId(uint32_t id) { id_ = id; }
	uint32_t GetId() const { return id_; }
	// 召喚した敵の番号(召喚されたのでなければ0)
	void SetSummonerId(uint32_t id) { summonerId_ = id; }
	uint32_t GetSummonerId() const { return summonerId_; }
	bool IsSummoned() const { return summonerId_ != 0; }

	// その場から動かない敵は、押されても動かない
	void SetPosition(const Vector2 position) override {
		if (!status_.isFixed) { Character::SetPosition(position); }
	}
	// 攻撃する相手までが、壁に遮られていないか(動かない敵は回り込めないので、壁越しでも攻撃する)
	bool HasAttackLine(const MapCheck* mapCheck, const Vector3& target) const;
	// 出現にかかる時間(秒)
	float GetAppearTime() const { return appearTime_; }
	// 出現の途中か(まだ動かない)
	bool IsAppearing() const { return appierTimer_.GetState() == TimerState::Running; }
	// 登場のカットインを出したか(ボス用)
	void SetIntroPlayed() { isIntroPlayed_ = true; }
	bool IsIntroPlayed() const { return isIntroPlayed_; }

	EnemyStatus GetStatus() const { return status_; }

	void SetAttackDir(Vector2 dir) { attackDir_ = dir; }
	// 範囲攻撃を置く位置(XZ。プレイヤーの位置)
	void SetAttackTarget(const Vector2& target) { attackTarget_ = target; }
	void SetState(std::unique_ptr<EnemyActionState> state) { nextState_ = std::move(state); }
	bool IsAttacking() const { return isAttacking_; }
	Timer& GetAttackTimer() { return attackCoolTimer_; }

	// 格(状態異常の発動に必要な量が変わる)
	void SetRank(EnemyRank rank) { rank_ = rank; }
	EnemyRank GetRank() const { return rank_; }
	// 画面に出す名前と肩書き
	void SetDisplayName(const std::string& name, const std::string& title) { displayName_ = name; title_ = title; }
	const std::string& GetDisplayName() const { return displayName_; }
	const std::string& GetTitle() const { return title_; }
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

	// 攻撃
	AttackSelector attackSelector_;	// 次に使う攻撃を選ぶ
	float baseMoveSpeed_ = 0.0f;	// 段階の倍率をかける前の移動速度
	// HPに合わせて攻撃の段階を進める(攻撃の実行中は呼ばない)。進んだら true
	bool UpdateAttackPhase();
	float attackDamageRate_ = 1.0f;
	AttackRunner attackRunner_;

	// 射撃クールダウン
	Timer attackCoolTimer_;
	// 出現してから最初に撃つまでの待ち時間(秒)。通常の敵は短めのランダム
	float RollFirstAttackWait() const;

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
	// 画面に出す名前と肩書き
	std::string displayName_;
	std::string title_;
	bool isIntroPlayed_ = false;	// 登場のカットインを出した

	// 召喚
	SummonFunc summon_;
	uint32_t id_ = 0;
	uint32_t summonerId_ = 0;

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
