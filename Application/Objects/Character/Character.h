#pragma once
#include "GameCommon.h"
#include "Objects/Weapon/ShooterInfo/ShooterInfo.h"
#include "Timer/Timer.h"
#include "HitboxDisplay/HitboxDisplay.h"
#include "Objects/Character/Reaction/CharacterReaction.h"
#include "Objects/Character/Status/StatusEffects.h"

class MapCheck;

/// <summary>
/// キャラクター基底
/// </summary>
class Character {
public:
	// トランスフォーム
	virtual Transform GetTransform() const { return transform_; }
	virtual void SetTransform(const Transform& transform) { transform_ = transform; }
	virtual void SetPosition(const Vector2 position) { transform_.translate = { position.x, transform_.translate.y, position.y }; }

	void MovePos(const Vector2& velocity);

	// 前フレーム位置
	virtual Vector3 GetPrePos() const { return prePos_; }

	// 半径
	float GetRadius() const { return radius_; }

	// 速度
	Vector3 GetVelocity() const { return velocity_; }

	// 重さ
	float GetWeight() const { return weight_; }

	// チーム
	Team GetTeam() const { return team_; }

	// ログ用の名前(敵の種類名など)
	void SetLogName(const std::string& name) { logName_ = name; }
	const std::string& GetLogName() const { return logName_; }

	// HP
	float GetHP() const { return hp_; }
	float GetMaxHP() const { return maxHp_; }

	// 死亡状態
	bool IsDead() const { return isDead_; }

	// 飛行
	bool CanFly() const { return canFly_; }

	// 無敵
	bool IsInvincible() const { return invincibleTimer_.IsActive(); }

	// 落下中
	bool IsFalling() const { return reaction_ && reaction_->GetCurrentState() == CharacterReactionState::Fall; }

	// 当たり判定に参加できるか
	bool IsCollidable() const { return !IsFalling(); }

	// 床の高さ
	static constexpr float kGroundY = 0.0f;

	// 回復
	void Heal(int addHP, int addMaxHP = 0) {
		hp_ += addHP;
		maxHp_ += addMaxHP;
		hp_ = (std::min)(hp_, maxHp_);
	}

	// 影を描く高さ(床と重ならないよう少し浮かせる)
	static constexpr float kShadowOffsetY = 0.01f;

	// 動けない状態が戻るときの処理
	virtual void OnStunEnd() {}
	virtual void OnFallEnd() {}

	// 現在の反応
	CharacterReactionState GetCurrentReaction();
	float GetReactionRemaining() const { return reaction_ ? reaction_->GetRemaining() : 0.0f; }

	// ---- 状態異常(プレイヤーと敵で共通。中身は StatusEffects) ----
	// 攻撃に付いた状態異常を溜める(modifier: 攻撃した側の補正)。このとき凍ったら true
	bool AddStatusStack(const StatusStack& stack, const StatusModifier& modifier = {});
	// 減速させる
	void Slow() { statusEffects_.AddSlow(); }
	// 凍っているか(動けず、攻撃もできない)
	bool IsFrozen() const { return statusEffects_.IsFrozen(); }
	// 燃えているか
	bool IsBurning() const { return statusEffects_.IsBurning(); }
	// 頭上のアイコン(UIの描画で呼ぶ)
	virtual void DrawStatusUI();

	// 被弾
	virtual void Hit(float damage, const Vector2& from);
	// 行動不能
	virtual void Stun(float time, const Vector2& velocity);
	// 落下
	virtual void Fall();
protected:
	// 状態異常
	StatusEffects statusEffects_;
	// 状態異常の時間を進め、燃えるダメージを与える(毎フレーム呼ぶ)
	void UpdateStatusEffects();
	// 状態異常を受ける側の種類(発動に必要な量が変わる)
	virtual StatusTarget GetStatusTarget() const = 0;
	// 状態異常のダメージを受ける(ノックバック・スタンなし。source: ログに残す名前)
	virtual void TakeStatusDamage(float damage, const std::string& source) = 0;

	// map判定
	MapCheck* mapCheck_ = nullptr;

	// 反応状態
	std::unique_ptr<CharacterReaction> reaction_;

	// トランスフォーム
	Transform transform_;
	Vector3 prePos_{};

	// 半径
	float radius_ = 0.5f;

	// 重さ(ぶつかったときの押し出しに関係)
	float weight_ = 10;

	// 速度
	Vector3 velocity_ = { 0,0,0 };

	// チーム
	Team team_;

	// hp
	float hp_ = 100;
	std::string logName_;
	float maxHp_ = 100;

	// 死亡
	bool isDead_ = false;

	// 飛行(穴に落ちない)
	bool canFly_ = false;

	// 無敵タイマー
	Timer invincibleTimer_;

	// ヒット範囲表示
	std::unique_ptr<HitboxDisplay> hitboxDisplay_;
};
