#pragma once
#include "Objects/Weapon/Weapon.h"
#include <array>
#include "Objects/Character/Character.h"
#include "Effect/TargetMarker/TargetMarker.h"
#include "Objects/Item/Passive/Passive.h"
#include "Wallet/Wallet.h"
#include "Objects/Character/Player/PlayerActionState/PlayerActionState.h"

class Camera;
class ItemManager;
class BulletManager;
class EnemyManager;
class MoneyUI;

/// <summary>
/// プレイヤー
/// </summary>
class Player : public Character {
public:
	~Player();

	// 初期化
	void Initialize(ItemManager* itemManager, MapCheck* mapCheck);
	// 更新
	void Update(Camera* camera, BulletManager* bulletManager, EnemyManager* enemyManager = nullptr);
	// 描画
	void Draw(Camera* camera);
	// アウトライン用マスクの描画(OutlineMaskパス中)
	void DrawOutline();

	// 被弾
	void Hit(float damage, const Vector2& from);

	// 各パッシブアイテム発動条件のイベント
	void OnDealDamage(const Vector2& pos);
	void OnEliminate(const Vector2& enemyPos);
	void OnHit(const Vector2& from);
	void OnDodge();

	void Move();
	void Trigger(BulletManager* bulletManager, Camera* camera);
	// 武器の銃口の位置を決める(壁の向こうに出ないようにする)
	void UpdateMuzzle(Weapon* weapon);
	static constexpr float kMuzzleWallMargin = 0.1f; // 壁で止めるとき、壁からどれだけ手前に出すか

	// 状態
	void OnStunEnd() override;
	void OnFallEnd() override;

	float GetInteractRadius() const { return interactRadius_; }
	Weapon* GetWeapon() const { return weapon_.get(); }
	Weapon* GetSubWeapon() const { return subWeapon_.get(); }
	std::vector<Passive*> GetPassives() const {
		std::vector<Passive*> result;
		for (auto& p : passives_) {
			result.push_back(p.get());
		};
		return result;
	}
	Wallet& GetWallet() { return wallet_; }
	bool IsDodging() { return GetCurrentState() == PlayerState::Dodge; }

	void SetWeapon(std::unique_ptr<Weapon> weapon);
	void AddPassive(std::unique_ptr<Passive> passive);

	// 現在の行動状態
	PlayerState GetCurrentState();

	void Stop();

private:
	// 自動ターゲット
	// (狙った敵がいれば hasTarget_ などに記録する)
	Vector2 ApplyAutoAim(const Vector2& aimDirection, MapCheck* mapCheck, EnemyManager* enemyManager);

	// ターゲット中の敵の足元の印
	std::unique_ptr<TargetMarker> targetMarker_;
	bool hasTarget_ = false;
	bool targetChanged_ = false;
	Vector3 targetPos_{};
	float targetRadius_ = 1.0f;
	const void* targetId_ = nullptr;	// 変わったかどうかの比較にだけ使う(参照はしない)

	// 武器トランスフォーム
	Transform weaponTransform_;

	// アイテム取得範囲
	float interactRadius_ = 1.5f;

	// 移動の速さ
	float moveSpeed_ = 10.0f;
	static constexpr float defaultMoveSpeed_ = 10.0f;

	// 攻撃の向き
	Vector2 attackDirection_ = {};
	// 狙う向きの入力
	Vector2 rawAimDirection_ = {};

	// 自動ターゲット
	bool autoAimEnabled_ = true;
	// 補正する角度
	static constexpr float kAutoAimAngle = 90.0f * std::numbers::pi_v<float> / 180.0f;
	// ターゲット半径
	static constexpr float kAutoAimRange = 30.0f;

	// 被弾時のスタン時間(動けない時間)
	float stunTime_ = 0.25f;
	// 被弾時、スタンが終わってからの無敵時間(動けるが、ダメージを受けない)
	float invincibleTimeAfterStun_ = 0.75f;

	Vector3 landPos_{};
	Timer hitColorTimer_;
	float invincibleTimeOnHit_ = 1.0f; // 落下から戻ったときの無敵時間
	float invincibleTimeOnDodge_ = 0.32f; // 回避の時間(PlayerDodge::kDuration)に合わせる

	// モデル
	std::unique_ptr<Model> model_;
	std::unique_ptr<Model> shadowModel_;
	std::unique_ptr<Model> instancing_[2];
	Transform instancingTransforms[4]{};

	// アクション状態
	std::unique_ptr<PlayerActionState> actionState_;

	// ダッシュ
	bool canBoost_ = false;
	int boostCoolTime_ = 10;

	// 射撃
	Timer shootCooldownTimer_;

	// 所持武器
	std::unique_ptr<Weapon> weapon_;
	std::unique_ptr<Weapon> subWeapon_;

	// 移動パーティクル
	std::unique_ptr<ParticleSystem> moveParticle_;
	const int moveParticleNum_ = 20;
	float moveParticleRange_ = 1.0f;
	int moveParticleEmitTimer_ = 0;
	int moveParticleEmitInterval_ = 20;


	// 当たり判定表示の濃さ(敵の弾が近いほど濃くする)
	float hitboxAlpha_ = 0.0f;
	static constexpr float kHitboxMinAlpha = 0.15f;		// 敵の弾が遠いとき
	static constexpr float kHitboxCombatAlpha = 0.6f;	// 戦闘中(敵がいる間)の最低の濃さ
	static constexpr float kHitboxNearDistance = 2.5f;	// これより近いと最も濃い
	static constexpr float kHitboxFarDistance = 7.0f;	// これより遠いと最も薄い

	// 回避中の光の粒
	std::unique_ptr<ParticleSystem> dodgeParticle_;
	static constexpr int kDodgeParticleNum = 48;

	// クールダウン表示
	std::unique_ptr<Sprite> shootCooldownSprite_;
	Vector2 scSize_ = { 70,20 };

	std::vector<std::unique_ptr<Passive>> passives_;

	// 所持金
	Wallet wallet_;

	ItemManager* itemManager_ = nullptr;

	// ---- モデルとアニメーション ----
	enum class Anim { Idle, Run, Roll, Hit, Death, Count };
	std::array<std::shared_ptr<Animation>, size_t(Anim::Count)> animations_{};
	Anim currentAnim_ = Anim::Idle;
	// 状態に合わせてアニメーションを切り替える
	void UpdateAnimation();
	void PlayAnimation(Anim anim, bool restart = false);
	// 描画用のトランスフォーム(モデルの大きさ・向きを合わせる)
	Transform ModelTransform(const Transform& transform) const;

	static constexpr const char* kModelDir = "Resources/Models/Player";
	static constexpr const char* kModelFile = "Player.glb";
	// Player.glb の中のアニメーション番号
	static constexpr int kAnimIdle = 6;		// Idle_Weapon
	static constexpr int kAnimRun = 13;		// Run_Holding
	static constexpr int kAnimRoll = 11;	// Roll
	static constexpr int kAnimHit = 9;		// RecieveHit
	static constexpr int kAnimDeath = 3;	// Death
	static constexpr float kAnimBlendTime = 0.12f;	// 切り替えにかける時間(秒)
	static constexpr float kRollPlayTime = 0.38f;	// 回避(0.32秒)に合わせた転がりの長さ
	// モデルの大きさ・向き(モデルの高さ約2.9 → 以前の人型(約1.7)に合わせる)
	static constexpr float kModelScale = 0.6f;
	static constexpr float kModelRotateY = 0.0f;

	// ライト
	int lightNumber_ = -1;
	const float directionFactor = 0.5f;
	const float kLightHeight = 1.0f;
};

