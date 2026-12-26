#pragma once
#include "Objects/Weapon/Weapon.h"
#include <array>
#include "Objects/Character/Character.h"
#include "Effect/TargetMarker/TargetMarker.h"
#include "Effect/ShotCooldown/ShotCooldownDisplay.h"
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
	// 描画(不透明なモデル: 影・残像・本体・武器)
	void Draw(Camera* camera);
	// 透明なものの描画(パーティクル・エフェクト・当たり判定などの表示・スプライト)
	// 不透明なものをすべて描いた後に呼ぶ
	void DrawTransparent();
	// アウトライン用マスクの描画(OutlineMaskパス中)
	void DrawOutline();

	// 被弾
	void Hit(float damage, const Vector2& from);

	// 各パッシブアイテム発動条件のイベント
	// パッシブの条件が起きたことを知らせる(fromPassive: パッシブが出した弾で起きたか)
	void OnDealDamage(const Vector2& pos, bool fromPassive);
	void OnEliminate(const Vector2& enemyPos, bool fromPassive);
	void OnHit(const Vector2& from);
	void OnDodge();
	void OnSwitchWeapon();
	// 攻撃の補正(持っているパッシブの分をまとめたもの)
	AttackModifier GetAttackModifier() const;
	// 撃つ攻撃の補正を、持っている武器に伝える
	void ApplyShotModifier();

	void Move();
	void Trigger(BulletManager* bulletManager, Camera* camera);
	// 武器の銃口の位置を決める(壁の向こうに出ないようにする)
	void UpdateMuzzle(Weapon* weapon);
	static constexpr float kMuzzleWallMargin = 0.1f; // 壁で止めるとき、壁からどれだけ手前に出すか

	// 状態
	void OnStunEnd() override;
	void OnFallEnd() override;

	float GetInteractRadius() const;
	Weapon* GetWeapon() const { return weapon_.get(); }
	Weapon* GetSubWeapon() const { return subWeapon_.get(); }
	// 弾が足りないのに撃とうとした回数(UI はこれが増えたら撃てない演出をする)
	unsigned int GetDryFireCount() const { return dryFireCount_; }
	std::vector<Passive*> GetPassives() const {
		std::vector<Passive*> result;
		for (auto& p : passives_) {
			result.push_back(p.get());
		};
		return result;
	}
	Wallet& GetWallet() { return wallet_; }
	bool IsDodging() const { return GetCurrentState() == PlayerState::Dodge; }
	// 回避のクールダウン中か(UIの表示用)
	bool IsDodgeCoolingDown() const { return dodgeCooldownTimer_.IsActive(); }
	// 回避のクールダウンの進み具合(0:回避した直後 → 1:回避できる)
	float GetDodgeCooldownProgress() const {
		if (!dodgeCooldownTimer_.IsActive() || dodgeCooldownTimer_.GetStartTime() <= 0.0f) { return 1.0f; }
		return 1.0f - dodgeCooldownTimer_.GetRemaining() / dodgeCooldownTimer_.GetStartTime();
	}

	void SetWeapon(std::unique_ptr<Weapon> weapon);
	// 持っている武器を両方なくす(チュートリアルは武器なしで始める)
	void ClearWeapons();
	void AddPassive(std::unique_ptr<Passive> passive);
	// 持っているパッシブを、読み直したデータにする(エディタで保存したとき)
	void RefreshPassives();

	// 穴に落ちたときにダメージを受けるか(チュートリアル中は受けない)
	void SetFallDamageEnabled(bool enabled) { isFallDamageEnabled_ = enabled; }

	// 現在の行動状態
	PlayerState GetCurrentState() const;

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
	// 武器をプレイヤーの前方に持つ位置へ合わせる
	void UpdateWeaponTransform();

	// 状態異常
	StatusTarget GetStatusTarget() const override { return StatusTarget::Player; }
	void TakeStatusDamage(float damage, const std::string& source) override;

	// ※ 移動の速さ・回避・被弾・落下・自動ターゲットなどの調整値は PlayerTuning(PlayerTuning.h)

	// 移動の速さ(武器の重さで減らした後)
	float moveSpeed_ = 0.0f;

	// 攻撃の向き
	Vector2 attackDirection_ = {};
	// 狙う向きの入力
	Vector2 rawAimDirection_ = {};

	Vector3 landPos_{};
	bool isFallDamageEnabled_ = true;	// 穴に落ちたときにダメージを受けるか
	Timer hitColorTimer_;

	// モデル
	std::unique_ptr<Model> model_;
	std::unique_ptr<Model> shadowModel_;
	std::unique_ptr<Model> instancing_[2];
	Transform instancingTransforms[4]{};

	// アクション状態
	std::unique_ptr<PlayerActionState> actionState_;

	// 回避(開始直後のフレームは回避できない)
	static constexpr int kDodgeStartDelayFrames = 10;
	int boostCoolTime_ = kDodgeStartDelayFrames;
	// 回避のクールダウン(回避を始めたときに PlayerTuning::dodgeCooldown 秒で開始)
	Timer dodgeCooldownTimer_;

	// 射撃
	Timer shootCooldownTimer_;

	// 所持武器
	std::unique_ptr<Weapon> weapon_;
	std::unique_ptr<Weapon> subWeapon_;

	// 移動パーティクル
	std::unique_ptr<ParticleSystem> moveParticle_;
	static constexpr int kMoveParticleNum = 20;
	static constexpr float kMoveParticleRange = 1.0f;		// 足元に出す範囲(一辺)
	int moveParticleEmitTimer_ = 0;
	static constexpr int kMoveParticleEmitInterval = 20;	// 歩いているとき、何フレームごとに出すか


	// 当たり判定表示の濃さ(敵の弾が近いほど濃くする)
	float hitboxAlpha_ = 0.0f;
	static constexpr float kHitboxMinAlpha = 0.15f;		// 敵の弾が遠いとき
	static constexpr float kHitboxCombatAlpha = 0.6f;	// 戦闘中(敵がいる間)の最低の濃さ
	static constexpr float kHitboxNearDistance = 2.5f;	// これより近いと最も濃い
	static constexpr float kHitboxFarDistance = 7.0f;	// これより遠いと最も薄い

	// 回避中の光の粒
	std::unique_ptr<ParticleSystem> dodgeParticle_;
	static constexpr int kDodgeParticleNum = 48;

	// 射撃の間隔の表示(足元の輪・照準・銃口の光・撃てるようになった知らせ)
	std::unique_ptr<ShotCooldownDisplay> shotCooldownDisplay_;

	// クールダウン表示(以前のバー。ShotCooldownTuning::showBar で出す)
	std::unique_ptr<Sprite> shootCooldownSprite_;
	static constexpr Vector2 kCooldownBarSize = { 70,20 };

	// 弾が足りないのに撃とうとした
	unsigned int dryFireCount_ = 0;	// 回数(UI に知らせる)
	float dryFireTimer_ = 0.0f;		// 次に知らせるまでの時間(押し続けている間)
	bool isDryFiring_ = false;		// このフレームで撃とうとして撃てなかった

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
	// モデルの大きさ・向き(モデルの高さ約2.9 → 以前の人型(約1.7)に合わせる)
	static constexpr float kModelScale = 0.6f;
	static constexpr float kModelRotateY = 0.0f;

	// ライト
	int lightNumber_ = -1;
	static constexpr float kLightForward = 0.5f;	// 狙う向きにどれだけずらすか
	static constexpr float kLightHeight = 1.0f;
};

