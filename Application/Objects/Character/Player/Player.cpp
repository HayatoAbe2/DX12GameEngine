#include "Player.h"
#include "Objects/Item/Passive/PassiveCatalog.h"
#include "RunLogger/RunLogger.h"
#include "UI/UISettings.h"
#include <limits>
#include "Objects/Character/Player/PlayerActionState/Dodge/PlayerDodge.h"
#include "Objects/Bullet/BulletManager.h"
#include "Map/MapCheck.h"
#include "Objects/Item/ItemManager.h"
#include "UI/DamagePopup/DamagePopupUI.h"
#include "Objects/Weapon/Weapon.h"
#include "Objects/Weapon/WeaponStatus.h"

#include "Objects/Character/Enemy/EnemyManager/EnemyManager.h"
#include <algorithm>
#include "UI/Money/MoneyUI.h"
#include "Controller.h"
#include "Objects/Character/Player/PlayerTuning.h"
#include "Effect/ShotCooldown/ShotCooldownTuning.h"

namespace {
	// ---- ライト ----
	constexpr float kLightDecay = 1.0f;
	constexpr float kLightIntensity = 0.5f;

	// ---- 残像(回避中) ----
	constexpr int kAfterimageCount = 2;
	constexpr float kAfterimageGray = 0.5f;			// 色の明るさ
	constexpr float kAfterimageAlphaStep = 0.25f;	// 1つ後ろになるごとに薄くする量

	// ---- 移動・回避の砂ぼこり ----
	constexpr int kMoveParticleLifeTime = 10;
	constexpr Vector4 kMoveParticleColor = { 0.6f, 0.6f, 0.6f, 1.0f };
	constexpr int kMoveParticleCountOnWalk = 3;		// 歩いているときに1回で出す数
	constexpr int kMoveParticleCountOnDodge = 5;	// 回避を始めたときに出す数
	constexpr float kMoveParticleOffsetY = -0.5f;	// 出す高さ(モデルの位置から)
	constexpr float kMoveParticleBackSpeed = 0.4f;	// 移動と逆向きに飛ばす速さ(移動の速さに対する倍率)

	// ---- 回避中の光の粒 ----
	constexpr int kDodgeParticleLifeTime = 16;
	constexpr int kDodgeParticlePerFrame = 2;
	constexpr float kDodgeParticleSizeMin = 0.25f;
	constexpr float kDodgeParticleSizeMax = 0.45f;
	constexpr float kDodgeParticleSpread = 0.3f;		// 横に散らす範囲
	constexpr float kDodgeParticleHeightMin = 0.3f;
	constexpr float kDodgeParticleHeightMax = 1.4f;
	constexpr float kDodgeParticleRiseSpeed = 0.02f;	// 昇る速さ(1フレームあたり)
	constexpr Vector4 kDodgeParticleColor = { 0.5f, 0.85f, 1.0f, 0.8f };

	// ---- 無敵中の点滅 ----
	constexpr float kInvincibleBlinkSpeed = 10.0f;		// 点滅の速さ
	constexpr float kInvincibleBrightnessMax = 2.0f;	// 最も明るいときの色(1 = 通常)
	constexpr float kInvincibleAlphaBase = 2.5f;		// アルファ = これ - 明るさ

	// ---- 被弾 ----
	constexpr Vector4 kHitFlashColor = { 3.0f, 3.0f, 3.0f, 1.0f };

	// ---- 連射間隔バー ----
	constexpr float kCooldownBarOffsetY = 2.5f;	// 画面中央からの高さ(バーの高さの何倍か)

	// ---- 撃てないのに撃とうとした(弾が足りない) ----
	constexpr float kDryFireRepeatTime = 0.4f;	// 押し続けている間、UIに知らせ直す間隔(秒)

	// ---- 当たり判定表示 ----
	constexpr float kHitboxAlphaFollowSpeed = 10.0f;	// 目標の濃さに近づく速さ

	// ---- パッシブアイテムのアイコン ----
	constexpr float kPassiveIconStartX = 500.0f;
	constexpr float kPassiveIconSpacing = 80.0f;

	// ---- その他 ----
	constexpr int kWalkSubSteps = 4;				// 1フレームの移動を何回に分けて壁判定するか
	constexpr float kMovingThreshold = 0.0001f;		// これより遅ければ止まっている(アニメーション)
	constexpr float kDodgeInputThreshold = 0.1f;	// 回避に必要な移動入力の大きさ
	constexpr float kAutoAimMinDistance = 0.001f;	// 重なっている敵は狙わない
	constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;
}

float Player::GetInteractRadius() const {
	return PlayerTuning::Get().interactRadius;
}

Player::~Player() {

}

void Player::Stop() {
	actionState_.reset();
}

void Player::Initialize(ItemManager* itemManager, MapCheck* mapCheck) {
	itemManager_ = itemManager;
	mapCheck_ = mapCheck;
	team_ = Team::Player;

	// 調整値
	const PlayerTuning& tuning = PlayerTuning::Get();
	maxHp_ = tuning.maxHp;
	hp_ = tuning.maxHp;
	radius_ = tuning.radius;
	weight_ = tuning.weight;
	moveSpeed_ = tuning.moveSpeed;

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();
	auto& light = ctx.Light();

	// ライト
	lightNumber_ = light.AddPointLight();
	PointLight& pointLight = light.GetPointLight(lightNumber_);
	pointLight.decay = kLightDecay;
	pointLight.intensity = kLightIntensity;

	model_ = asset.LoadModel(kModelDir, kModelFile);
	model_->SetLightingGroup(LightingGroup::Character); // 暗い中でも見えるように

	// 影(同じモデルを黒くつぶして描く)
	shadowModel_ = asset.LoadModel(kModelDir, kModelFile);
	for (auto& mat : shadowModel_->GetMaterials()) {
		MaterialData matData = mat->GetData();
		matData.color = { 0,0,0,1 };
		mat->SetData(matData);
	}

	// アニメーション
	{
		std::vector<std::shared_ptr<Animation>> loaded = asset.LoadAnimation(kModelDir, kModelFile);
		auto get = [&](int index) -> std::shared_ptr<Animation> {
			return (index >= 0 && index < int(loaded.size())) ? loaded[index] : nullptr;
			};
		animations_[size_t(Anim::Idle)] = get(kAnimIdle);
		animations_[size_t(Anim::Run)] = get(kAnimRun);
		animations_[size_t(Anim::Roll)] = get(kAnimRoll);
		animations_[size_t(Anim::Hit)] = get(kAnimHit);
		animations_[size_t(Anim::Death)] = get(kAnimDeath);
		for (Anim loop : { Anim::Idle, Anim::Run }) {
			if (auto& a = animations_[size_t(loop)]) { a->isLoop = true; }
		}
		if (auto& roll = animations_[size_t(Anim::Roll)]) { roll->SetTotalDuration(tuning.rollAnimTime); }
	}
	currentAnim_ = Anim::Idle;
	if (auto& idle = animations_[size_t(Anim::Idle)]) {
		model_->SetAnimation(idle);
		shadowModel_->SetAnimation(idle);
	}

	// 残像(転がっている姿)
	for (int i = 0; i < kAfterimageCount; ++i) {
		instancing_[i] = asset.LoadModel(kModelDir, kModelFile);
		if (auto& roll = animations_[size_t(Anim::Roll)]) { instancing_[i]->SetAnimation(roll); }
		for (auto& mat : instancing_[i]->GetMaterials()) {
			MaterialData data = mat->GetData();
			data.color = { kAfterimageGray, kAfterimageGray, kAfterimageGray, 1.0f - (i + 1) * kAfterimageAlphaStep };
			data.enableLighting = false;
			mat->SetData(data);
		}
	}

	// 方向線
	// ターゲットの印
	targetMarker_ = std::make_unique<TargetMarker>();

	// 移動時パーティクル
	moveParticle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kMoveParticleNum);
	moveParticle_->SetLifeTime(kMoveParticleLifeTime);
	moveParticle_->SetColor(kMoveParticleColor);

	dodgeParticle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kDodgeParticleNum);
	dodgeParticle_->SetLifeTime(kDodgeParticleLifeTime);
	dodgeParticle_->SetColor({ 1,1,1,1 });

	shootCooldownSprite_ = asset.LoadSprite("Resources/Debug/White1x1.png");
	shootCooldownSprite_->SetPivot({ 0.0f,0.5f });
	shootCooldownSprite_->SetSize(kCooldownBarSize);
	Vector2 windowSize = ctx.GetUISize();
	shootCooldownSprite_->SetPosition({ (windowSize.x - kCooldownBarSize.x) / 2.0f, windowSize.y / 2.0f - kCooldownBarSize.y * kCooldownBarOffsetY });

	attackDirection_ = Normalize(Vector2(1, 0));
	rawAimDirection_ = attackDirection_;
	transform_.rotate.y = -std::atan2(attackDirection_.y, attackDirection_.x) + std::numbers::pi_v<float> / 2.0f;

	// ヒット範囲表示
	hitboxDisplay_ = std::make_unique<HitboxDisplay>(team_);

	// 射撃の間隔の表示
	shotCooldownDisplay_ = std::make_unique<ShotCooldownDisplay>();
}

void Player::Update(Camera* camera, BulletManager* bulletManager, EnemyManager* enemyManager) {
	auto& ctx = GameContext::GetInstance();
	auto& audio = ctx.Audio();
	auto& input = ctx.Input();
	auto& light = ctx.Light();
	const PlayerTuning& tuning = PlayerTuning::Get();

	// 調整値の変更をすぐ反映する(HPは途中で変えない)
	radius_ = tuning.radius;
	weight_ = tuning.weight;

	prePos_ = transform_.translate;

	// 状態異常(スタン中・回避中も時間が進む)
	UpdateStatusEffects();

	// 凍っている間は、その姿勢のまま止める
	if (!IsFrozen()) { model_->Update(); }
	Vector2 d = attackDirection_ * kLightForward;
	light.GetPointLight(lightNumber_).position = prePos_ + Vector3{ d.x, kLightHeight, d.y };

	invincibleTimer_.Update();
	dodgeCooldownTimer_.Update();
	Vector4 bodyColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	if (invincibleTimer_.IsActive() && GetCurrentState() != PlayerState::Dodge) {
		// 無敵表示
		float t = invincibleTimer_.GetRemaining() * kInvincibleBlinkSpeed;
		float strength = (std::sin(t) + 1.0f) * 0.5f; // 0~1
		float c = Lerp(1.0f, kInvincibleBrightnessMax, strength);
		bodyColor = { c, c, c, kInvincibleAlphaBase - c };
	}
	for (auto& mat : model_->GetMaterials()) {
		MaterialData matD = mat->GetData();
		matD.color = bodyColor;
		mat->SetData(matD);
	}

	if (hitColorTimer_.IsActive()) {
		hitColorTimer_.Update();

		if (hitColorTimer_.GetState() == TimerState::Finished) {
			for (auto& mesh : model_->GetData()->meshes) {
				auto data = model_->GetMaterial(0)->GetData();
				data.color = { 1.0f,1.0f,1.0f,1.0f };
				model_->GetMaterial(0)->SetData(data);
			}
		}
	}

	// 凍結の色(無敵の点滅の色に重ねる)
	statusEffects_.ApplyTint(*model_, &bodyColor);

	// ターゲットの印(前のフレームに狙った敵)
	targetMarker_->Update(hasTarget_, targetPos_, targetRadius_, targetChanged_);
	targetChanged_ = false;

	if (reaction_) {
		// 反応中は狙いを更新しないので、印は消しておく
		hasTarget_ = false;
		targetId_ = nullptr;
		// 現在の反応状態の処理(終わったら解除)
		auto* activeReaction = reaction_.get();
		if (activeReaction->Update(this) && reaction_.get() == activeReaction) reaction_.reset();
	} else if (IsFrozen()) {
		// 凍っている間は、移動も回避も攻撃もできない(武器の時間も止まる)
		hasTarget_ = false;
		targetId_ = nullptr;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		UpdateWeaponTransform();	// ノックバックで動いた分、武器の位置を合わせる
	} else {
		if (actionState_) {
			// 現在の行動の処理(終わったら解除)
			auto* activeState = actionState_.get();
			if (activeState->Update(this, mapCheck_) && actionState_.get() == activeState) actionState_.reset();
		} else {
			Move();

			// 行動Stateの処理
			if (actionState_) {
				auto* activeState = actionState_.get();
				if (activeState->Update(this, mapCheck_) && actionState_.get() == activeState) actionState_.reset();
			}
		}

		// パッシブアイテムの更新
		for (auto& p : passives_) {
			p->Update(weapon_.get(), subWeapon_.get());
		}
		ApplyShotModifier();

		// アイテム取得
		if (input.keyboard.IsRelease(DIK_F) || input.gamepad.IsRelease(XINPUT_GAMEPAD_A)) {
			itemManager_->Interact(this);
		}

		// 攻撃の向き
		if (input.gamepad.IsConnected()) {
			if (Length(input.gamepad.GetRightStick()) > kStickDeadzone) {
				Vector2 dir;
				dir.x = input.gamepad.GetRightStick().x;
				dir.y = input.gamepad.GetRightStick().y;

				rawAimDirection_ = Normalize(Vector2(dir.x, dir.y));
			}
		} else {
			// 画面上のプレイヤー位置からマウスへの向き(カメラの位置に関係なくプレイヤー基準)
			Vector2 win = ctx.GetWindowSize();
			Vector2 mouse = input.mouse.GetPosition() - ctx.GetSceneOrigin();	// シーンが映っている範囲の中の位置にする
			mouse.y = win.y - mouse.y;

			Vector2 playerScreen = camera ? camera->WorldToScreen(transform_.translate) : win / 2.0f;
			playerScreen.y = win.y - playerScreen.y;

			Vector2 toMouse = mouse - playerScreen;
			if (Length(toMouse) > 0.0f) {
				Vector2 dir = Normalize(toMouse);
				rawAimDirection_ = { dir.x,dir.y };
			}
		}
		// 自動ターゲット
		attackDirection_ = ApplyAutoAim(rawAimDirection_, mapCheck_, enemyManager);
		// プレイヤーの向き
		transform_.rotate.y = -std::atan2(attackDirection_.y, attackDirection_.x) + std::numbers::pi_v<float> / 2.0f;

		// 減速
		if (weapon_) {
			float weight = weapon_->GetData().stats.weight;
			moveSpeed_ = tuning.moveSpeed * (1.0f - weight);
		} else {
			moveSpeed_ = tuning.moveSpeed;
		}
		// 減速・凍結で遅くなる
		moveSpeed_ *= statusEffects_.GetMoveSpeedRate();

		if (weapon_) {
			// 武器のトランスフォームと銃口(弾・溜めエフェクトの位置)。武器の更新より先に決める
			UpdateWeaponTransform();
			UpdateMuzzle(weapon_.get());
			if (subWeapon_) { UpdateMuzzle(subWeapon_.get()); }
			// 範囲攻撃を置く位置(自動ターゲットの敵。いなければ武器ごとの前方)
			for (Weapon* weapon : { weapon_.get(), subWeapon_.get() }) {
				if (!weapon) { continue; }
				if (hasTarget_) {
					weapon->SetTarget(ToXZ(targetPos_));
				} else {
					weapon->ClearTarget();
				}
			}

			bool isFiring = input.mouse.IsPress(MouseButton::Left) || input.gamepad.GetRTrigger() > kTriggerThreshold;
			weapon_->Update(transform_.translate, attackDirection_, bulletManager, this, isFiring);

			if (subWeapon_) {
				subWeapon_->Update(transform_.translate, attackDirection_, bulletManager, this);

				// 入れ替え(コントローラーは RB・LB のどちらでも。表示は RB)
				const bool swapPad = input.gamepad.IsTrigger(XINPUT_GAMEPAD_RIGHT_SHOULDER) || input.gamepad.IsTrigger(XINPUT_GAMEPAD_LEFT_SHOULDER);
				if ((input.keyboard.IsTrigger(DIK_TAB) || swapPad) && weapon_->CanChange()) {
					weapon_.swap(subWeapon_);
					OnSwitchWeapon();
					ApplyShotModifier(); // 持ち替えで始まった強化を、この直後の1発から効かせる
				}
			}

			// 撃てないのに撃とうとしたときの知らせ(押し続けている間は間をあけて繰り返す。離したら次はすぐ知らせる)
			dryFireTimer_ = isDryFiring_ ? (std::max)(dryFireTimer_ - ctx.GetDeltatime(), 0.0f) : 0.0f;
			isDryFiring_ = false;

			if (!shootCooldownTimer_.IsActive()) {
				// 射撃
#ifdef USE_IMGUI
				if (ctx.IsSceneWindowHovered()) {
#endif
					if (input.mouse.IsPress(MouseButton::Left)) {
						Trigger(bulletManager, camera);
					}
#ifdef USE_IMGUI
				}
#endif
				if (input.gamepad.GetRTrigger() > kTriggerThreshold) {
					Trigger(bulletManager, camera);
				}

			} else {
				shootCooldownTimer_.Update();
			}

			const float startTime = shootCooldownTimer_.GetStartTime();
			const float cooldownProgress = startTime > 0.0f
				? 1.0f - shootCooldownTimer_.GetRemaining() / startTime
				: 1.0f;
			shootCooldownSprite_->SetSize({ kCooldownBarSize.x * cooldownProgress, kCooldownBarSize.y });
		}
	}

	// 射撃の間隔の表示
	{
		const float startTime = shootCooldownTimer_.GetStartTime();
		ShotCooldownDisplay::State state;
		state.footPosition = transform_.translate;
		state.muzzlePosition = weaponTransform_.translate;
		state.aimDirection = rawAimDirection_;
		const Vector2 win = ctx.GetWindowSize();
		const Vector2 mouse = input.mouse.GetPosition() - ctx.GetSceneOrigin();
		if (win.x > 0.0f && win.y > 0.0f) {
			state.mouseNdc = { mouse.x / win.x * 2.0f - 1.0f, 1.0f - mouse.y / win.y * 2.0f };
		}
		state.useGamepad = input.gamepad.IsConnected();
		state.hasWeapon = weapon_ != nullptr;
		state.isCooling = shootCooldownTimer_.IsActive();
		state.progress = (state.isCooling && startTime > 0.0f) ? 1.0f - shootCooldownTimer_.GetRemaining() / startTime : 1.0f;
		state.coolTime = startTime;
		state.dryFireCount = dryFireCount_;
		shotCooldownDisplay_->Update(state, camera);
	}

	moveParticle_->Update();

	// 回避中は光の粒を残す
	dodgeParticle_->Update();
	if (IsDodging()) {
		for (int i = 0; i < kDodgeParticlePerFrame; ++i) {
			ParticleEmitParam p;
			float s = ctx.RandomFloat(kDodgeParticleSizeMin, kDodgeParticleSizeMax);
			p.transform = { Vector3{ s, s, s }, {}, transform_.translate + Vector3{
				ctx.RandomFloat(-kDodgeParticleSpread, kDodgeParticleSpread),
				ctx.RandomFloat(kDodgeParticleHeightMin, kDodgeParticleHeightMax),
				ctx.RandomFloat(-kDodgeParticleSpread, kDodgeParticleSpread) } };
			p.velocity = { 0.0f, kDodgeParticleRiseSpeed, 0.0f };
			p.color = kDodgeParticleColor;
			p.lifeTime = kDodgeParticleLifeTime;
			p.endScale = 0.0f;
			dodgeParticle_->Emit(p);
		}
	}

	// 当たり判定表示の濃さ(近くの敵の弾との距離で決める)
	{
		float nearest = FLT_MAX;
		if (bulletManager) {
			for (Bullet* bullet : bulletManager->GetBullets()) {
				if (bullet->IsDead() || bullet->GetTeam() != Team::Enemy) { continue; }
				float distance = Length(bullet->GetCollider().center - ToXZ(transform_.translate)) - bullet->GetCollider().radius;
				nearest = (std::min)(nearest, distance);
			}
		}
		float danger = std::clamp((kHitboxFarDistance - nearest) / (kHitboxFarDistance - kHitboxNearDistance), 0.0f, 1.0f);
		float target = kHitboxMinAlpha + (1.0f - kHitboxMinAlpha) * danger;
		// 戦闘中(敵がいる間)は、弾が遠くても一定の濃さを保つ
		if (enemyManager && !enemyManager->GetEnemies().empty()) {
			target = (std::max)(target, kHitboxCombatAlpha);
		}
		hitboxAlpha_ += (target - hitboxAlpha_) * (std::min)(1.0f, ctx.GetDeltatime() * kHitboxAlphaFollowSpeed);
	}

	// 残像
	instancingTransforms[3] = instancingTransforms[2];
	instancingTransforms[2] = instancingTransforms[1];
	instancingTransforms[1] = instancingTransforms[0];
	instancingTransforms[0] = transform_;

	instancing_[0]->SetTransform(ModelTransform(instancingTransforms[1]));
	instancing_[1]->SetTransform(ModelTransform(instancingTransforms[2]));
	for (int i = 0; i < kAfterimageCount; ++i) {
		instancing_[i]->Update();
	}

	if (hp_ <= 0.0f) {
		isDead_ = true;
		// 倒れたあとは更新されないので、凍結の色が残らないようここで戻す
		statusEffects_.Clear();
		statusEffects_.ApplyTint(*model_, &bodyColor);
	}

	// アニメーション
	UpdateAnimation();
	if (!IsFrozen()) { shadowModel_->Update(); }
}

void Player::UpdateWeaponTransform() {
	const PlayerTuning& tuning = PlayerTuning::Get();
	weaponTransform_ = transform_;
	weaponTransform_.translate += {
		std::sin(transform_.rotate.y) * tuning.weaponHoldDistance,
		tuning.weaponHoldHeight,
		std::cos(transform_.rotate.y) * tuning.weaponHoldDistance }; // 前方に配置
}

void Player::TakeStatusDamage(float damage, const std::string& source) {
	// 無敵時間に関係なく受け、無敵時間も始めない(HPが0になったときの処理は Update の最後)
	DamagePopupUI::Spawn(transform_.translate, damage, DamagePopupUI::Kind::Taken);
	const float hpBefore = hp_;
	hp_ -= damage;
	RunLogger::Get().TakeDamage(source, "", hpBefore - (std::max)(hp_, 0.0f), hp_, maxHp_);
}

Transform Player::ModelTransform(const Transform& transform) const {
	Transform t = transform;
	t.scale = t.scale * kModelScale;
	t.rotate.y += kModelRotateY;
	return t;
}

void Player::PlayAnimation(Anim anim, bool restart) {
	const auto& animation = animations_[size_t(anim)];
	if (!animation) { return; }
	if (anim == currentAnim_ && !restart) { return; }
	for (Model* model : { model_.get(), shadowModel_.get() }) {
		if (model->IsUseAnimation()) {
			model->ChangeAnimation(animation, kAnimBlendTime, 0.0f, restart);
		} else {
			model->SetAnimation(animation);
		}
	}
	currentAnim_ = anim;
}

void Player::UpdateAnimation() {
	// 優先順: 死亡 > 回避 > 被弾(のけぞり中) > 走る > 待機
	if (isDead_) {
		PlayAnimation(Anim::Death);
		return;
	}
	// 凍っている間は姿勢を変えない
	if (IsFrozen()) { return; }
	if (GetCurrentState() == PlayerState::Dodge) {
		// 回避を始めたときは最初から転がる(長さは調整値に合わせる)
		if (currentAnim_ != Anim::Roll) {
			if (auto& roll = animations_[size_t(Anim::Roll)]) { roll->SetTotalDuration(PlayerTuning::Get().rollAnimTime); }
		}
		PlayAnimation(Anim::Roll, currentAnim_ != Anim::Roll);
		return;
	}
	if (GetCurrentReaction() == CharacterReactionState::Stun) {
		PlayAnimation(Anim::Hit, currentAnim_ != Anim::Hit);
		return;
	}
	bool moving = Length(Vector2{ velocity_.x, velocity_.z }) > kMovingThreshold;
	PlayAnimation(moving ? Anim::Run : Anim::Idle);
}

void Player::DrawOutline() {
	auto& render = GameContext::GetInstance().Render();

	// アウトライン描画
	render.DrawModel(model_.get());
}

void Player::Draw(Camera* camera) {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	// 影描画
	Transform shadowTransform;
	if (GetCurrentReaction() != CharacterReactionState::Fall) {
		shadowTransform = ModelTransform(transform_);
		shadowTransform.scale.y = 0.0f;
		shadowTransform.translate.y = kShadowOffsetY;
		shadowModel_->SetTransform(shadowTransform);
		render.DrawModel(shadowModel_.get());
	}
	if (GetCurrentState() == PlayerState::Dodge) {
		for (int i = 0; i < kAfterimageCount; ++i) {
			render.AddPostEffect(PostEffectType::BoxFilter5x5);
			render.AddPostEffect(PostEffectType::GaussianFilter3x3);
			render.DrawModel(instancing_[i].get());
		}
	}

	model_->SetTransform(ModelTransform(transform_));
	render.DrawModel(model_.get());

	if (weapon_) {
		// 影描画
		shadowTransform = weaponTransform_;
		shadowTransform.scale.y = 0.0f;
		shadowTransform.translate.y = kShadowOffsetY;
		weapon_->GetShadowModel()->SetTransform(shadowTransform);
		render.DrawModel(weapon_->GetShadowModel());

		// 武器描画
		weapon_->GetModel()->SetTransform(weaponTransform_);
		render.DrawModel(weapon_->GetModel());
	}
}

void Player::DrawTransparent() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	// 所持パッシブのアイコン
	for (auto& p : passives_) {
		p->Draw();
	}

	if (weapon_) {
		// 武器のエフェクト(チャージなど)
		weapon_->Draw();

		// クールダウン表示(以前のバー)
		if (ShotCooldownTuning::Get().showBar && shootCooldownTimer_.IsActive() && UISettings::ShowUI()) {
			render.DrawSprite(shootCooldownSprite_.get());
		}

		// 射撃の間隔の表示(足元の輪・照準・銃口の光・撃てるようになった知らせ)
		if (!IsDead()) {
			shotCooldownDisplay_->Draw();
		}
	}

	// パーティクル
	render.DrawParticle(moveParticle_.get(), BlendMode::Add);
	render.DrawParticle(dodgeParticle_.get(), BlendMode::Add);
	statusEffects_.DrawParticle();

	// 当たり判定表示(敵の弾が近いときだけ濃く)
	hitboxDisplay_->SetAlpha(hitboxAlpha_);
	hitboxDisplay_->Update(radius_, ToXZ(transform_.translate));
	if (UISettings::ShowMarkers()) {
		hitboxDisplay_->Draw();
	}

	// ターゲット中の敵の足元
	if (!IsDead() && UISettings::ShowMarkers()) {
		targetMarker_->Draw();
	}
}

void Player::Hit(float damage, const Vector2& from) {
	// 落下中は受け付けない(復帰位置が落下途中の位置で上書きされないように)
	if (!IsCollidable()) { return; }

	if (!invincibleTimer_.IsActive()) {

		if (damage > 0) {
			const PlayerTuning& tuning = PlayerTuning::Get();
			hp_ -= damage;
			// 無敵時間 = スタン + スタン後の無敵
			invincibleTimer_.Start(tuning.stunTime + tuning.invincibleAfterStun);

			// 受けたダメージを表示
			DamagePopupUI::Spawn(transform_.translate, damage, DamagePopupUI::Kind::Taken);

			// ノックバック
			Vector2 knockbackVel = Normalize(ToXZ(model_->GetTransform().translate) - from) * tuning.knockbackSpeed;

			// 行動不能
			Character::Stun(tuning.stunTime, knockbackVel);

			// ダメージを受けると色変更
			auto data = model_->GetMaterial(0)->GetData();
			data.color = kHitFlashColor;
			model_->GetMaterial(0)->SetData(data);
			hitColorTimer_.Start(tuning.hitFlashTime);

			// 被ダメージ時の位置を記憶
			landPos_ = transform_.translate;
		}
	}
}

void Player::OnDealDamage(const Vector2& pos, bool fromPassive) {
	for (auto& p : passives_) {
		p->OnTrigger(PassiveTrigger::DealDamage, pos, this, fromPassive);
	}
}
void Player::OnEliminate(const Vector2& enemyPos, bool fromPassive) {
	for (auto& p : passives_) {
		p->OnTrigger(PassiveTrigger::Eliminate, enemyPos, this, fromPassive);
	}
}
void Player::OnHit(const Vector2& from) {
	for (auto& p : passives_) {
		p->OnTrigger(PassiveTrigger::Hit, from, this, false);
	}
}
void Player::OnDodge() {
	for (auto& p : passives_) {
		p->OnTrigger(PassiveTrigger::Dodge, ToXZ(transform_.translate), this, false);
	}
}
void Player::OnSwitchWeapon() {
	for (auto& p : passives_) {
		p->OnTrigger(PassiveTrigger::SwitchWeapon, ToXZ(transform_.translate), this, false);
	}
}
void Player::ApplyShotModifier() {
	const ShotModifier shotModifier = GetAttackModifier().shot;
	for (Weapon* weapon : { weapon_.get(), subWeapon_.get() }) {
		if (weapon) { weapon->SetShotModifier(shotModifier); }
	}
}
AttackModifier Player::GetAttackModifier() const {
	AttackModifier modifier;
	for (auto& p : passives_) {
		p->ModifyAttack(modifier);
	}
	return modifier;
}

void Player::Move() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();

	// 入力方向
	Vector2 dir = { 0,0 };

	// 移動
	if (Length(input.gamepad.GetLeftStick()) > kStickDeadzone) {
		dir.x = input.gamepad.GetLeftStick().x;
		dir.y = -input.gamepad.GetLeftStick().y;
	}

	if (input.keyboard.IsPress(DIK_A)) {
		dir.x = -1;
	}

	if (input.keyboard.IsPress(DIK_D)) {
		dir.x = 1;
	}

	if (input.keyboard.IsPress(DIK_W)) {
		dir.y = -1;
	}

	if (input.keyboard.IsPress(DIK_S)) {
		dir.y = 1;
	}

	// 入力を反映
	Vector2 normalized = Normalize(dir);
	velocity_.x = normalized.x * moveSpeed_ * ctx.GetDeltatime();
	velocity_.z = -normalized.y * moveSpeed_ * ctx.GetDeltatime();

	boostCoolTime_--;

	// ダッシュ入力
	if ((input.keyboard.IsTrigger(DIK_SPACE) || input.gamepad.GetLTrigger() >= kTriggerThreshold) && Length(normalized) > kDodgeInputThreshold && boostCoolTime_ < 0 && !dodgeCooldownTimer_.IsActive()) {
		Vector3 dodgeDirection = { normalized.x,0,-normalized.y };
		actionState_ = std::make_unique<PlayerDodge>();
		// 次に回避できるまでの時間(回避を始めたときから数える)
		dodgeCooldownTimer_.Start(PlayerTuning::Get().dodgeCooldown);
		// ダッシュ前の位置を記憶
		landPos_ = transform_.translate;

		for (int i = 0; i < kMoveParticleCountOnDodge; ++i) {
			Vector3 randomVector = {
			ctx.RandomFloat(-kMoveParticleRange / 2.0f, kMoveParticleRange / 2.0f),
			kMoveParticleOffsetY,
			ctx.RandomFloat(-kMoveParticleRange / 2.0f, kMoveParticleRange / 2.0f),
			};
			Transform transform = model_->GetTransform();
			transform.translate += randomVector;
			transform.scale = { 1.0f,1.0f,1.0f };
			moveParticle_->Emit(transform, -velocity_ * kMoveParticleBackSpeed);
		}
		moveParticleEmitTimer_ = 0;

		invincibleTimer_.Start(PlayerTuning::Get().dodgeInvincibleTime);
		return;
	}

	// 速度をもとに移動
	Vector2 pos = { transform_.translate.x,transform_.translate.z };
	for (int i = 0; i < kWalkSubSteps; ++i) {
		pos.x += velocity_.x / float(kWalkSubSteps);
		mapCheck_->ResolveCollisionX(pos, radius_, GetCurrentState() == PlayerState::Dodge);
		pos.y += velocity_.z / float(kWalkSubSteps);
		mapCheck_->ResolveCollisionY(pos, radius_, GetCurrentState() == PlayerState::Dodge);
	}
	transform_.translate.x = pos.x;
	transform_.translate.z = pos.y;

	if (velocity_.x != 0 || velocity_.z != 0) {
		// 移動による向き変更
		transform_.rotate.y = -std::atan2(velocity_.z, velocity_.x) + std::numbers::pi_v<float> / 2.0f;

		// パーティクル
		moveParticleEmitTimer_++;
		if (moveParticleEmitTimer_ >= kMoveParticleEmitInterval) {
			for (int i = 0; i < kMoveParticleCountOnWalk; ++i) {
				Vector3 randomVector = {
				ctx.RandomFloat(-kMoveParticleRange / 2.0f, kMoveParticleRange / 2.0f),
				kMoveParticleOffsetY,
				ctx.RandomFloat(-kMoveParticleRange / 2.0f, kMoveParticleRange / 2.0f),
				};
				Transform transform = model_->GetTransform();
				transform.translate += randomVector;
				transform.scale = { 1.0f,1.0f,1.0f };
				moveParticle_->Emit(transform, -velocity_ * kMoveParticleBackSpeed);
			}
			moveParticleEmitTimer_ = 0;
		}
	}
}

Vector2 Player::ApplyAutoAim(const Vector2& aimDirection, MapCheck* mapCheck, EnemyManager* enemyManager) {
	hasTarget_ = false;
	const PlayerTuning& tuning = PlayerTuning::Get();
	if (!tuning.autoAimEnabled || !enemyManager || !mapCheck) { targetId_ = nullptr; return aimDirection; }

	const Vector2 origin = ToXZ(transform_.translate);
	const float cosLimit = std::cos(tuning.autoAimAngle * kDegToRad);

	// 角度の近い順に並べるための候補(cos が大きいほど近い)
	struct Candidate {
		float cosAngle;
		Vector2 direction;
		Vector3 position;
		float radius;
		const void* id;
	};
	std::vector<Candidate> candidates;

	for (Enemy* enemy : enemyManager->GetEnemies()) {
		if (!enemy || enemy->IsDead()) { continue; }

		const Vector3 enemyPos = enemy->GetTransform().translate;
		const Vector2 toEnemy = ToXZ(enemyPos) - origin;
		const float distance = Length(toEnemy);
		if (distance < kAutoAimMinDistance || distance > tuning.autoAimRange) { continue; }

		const Vector2 direction = toEnemy / distance;
		const float cosAngle = Dot(aimDirection, direction);
		if (cosAngle < cosLimit) { continue; }

		candidates.push_back({ cosAngle, direction, enemyPos, enemy->GetRadius(), enemy });
	}
	std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) { return a.cosAngle > b.cosAngle; });

	// 角度の近い敵から、射線が通っている最初の敵に合わせる
	for (const Candidate& candidate : candidates) {
		if (mapCheck->EnemyCanSeePlayer(transform_.translate, candidate.position)) {
			hasTarget_ = true;
			targetChanged_ = targetChanged_ || candidate.id != targetId_;
			targetId_ = candidate.id;
			targetPos_ = candidate.position;
			targetRadius_ = candidate.radius;
			return candidate.direction;
		}
	}
	targetId_ = nullptr;
	return aimDirection;
}

void Player::UpdateMuzzle(Weapon* weapon) {
	if (!weapon) { return; }

	// 銃口: 武器の位置から、武器の向きで銃口の位置(補正後の武器の座標)へ
	const float yaw = weaponTransform_.rotate.y;
	const Vector3 forward = { std::sin(yaw), 0.0f, std::cos(yaw) };
	const Vector3 right = { std::cos(yaw), 0.0f, -std::sin(yaw) };
	const Vector3& local = weapon->GetMuzzleLocal();
	Vector3 muzzle = weaponTransform_.translate +
		right * (local.x * weaponTransform_.scale.x) +
		Vector3{ 0.0f, local.y * weaponTransform_.scale.y, 0.0f } +
		forward * (local.z * weaponTransform_.scale.z);

	// プレイヤーの中心から銃口までの間に壁があれば、壁の手前に出す(壁の向こうに弾を出さない)
	bool blocked = false;
	if (mapCheck_) {
		const Vector2 start = ToXZ(transform_.translate);
		const Vector2 end = ToXZ(muzzle);
		const float t = mapCheck_->LineHitWall(start, end);
		if (t <= 1.0f) {
			const Vector2 toMuzzle = end - start;
			const float distance = Length(toMuzzle);
			// 壁の少し手前(弾はそこからすぐ壁に当たる)
			const float safe = (std::max)(distance * t - kMuzzleWallMargin, 0.0f);
			const Vector2 pos = distance > 0.0001f ? start + toMuzzle / distance * safe : start;
			muzzle.x = pos.x;
			muzzle.z = pos.y;
			blocked = true;
		}
	}
	weapon->SetMuzzle(muzzle, blocked);
}

void Player::Trigger(BulletManager* bulletManager, Camera* camera) {
	if (weapon_) {
		// 撃てない
		if (weapon_->GetCharge() < 1.0f) {
			isDryFiring_ = true;
			if (dryFireTimer_ <= 0.0f) {
				++dryFireCount_;
				dryFireTimer_ = kDryFireRepeatTime;
			}
		}
		// 撃てなかった(弾切れ・溜め中)ときは0が返る。そのときはタイマーを動かさない(連射間隔バーが点滅するため)
		const float coolTime = weapon_->Trigger(weaponTransform_.translate, attackDirection_, bulletManager, this);
		if (coolTime > 0.0f) {
			shootCooldownTimer_.Start(coolTime);
		}
	}
}

void Player::OnFallEnd() {
	const PlayerTuning& tuning = PlayerTuning::Get();
	if (isFallDamageEnabled_) {
		float hpBefore = hp_;
		hp_ -= maxHp_ * tuning.fallDamageRate;
		RunLogger::Get().TakeDamage("落下", "", hpBefore - (std::max)(hp_, 0.0f), hp_, maxHp_);
	}
	invincibleTimer_.Start(tuning.invincibleAfterFall);

	// その前にいた位置に戻す(高さは常に床の高さにする)
	transform_.translate = { landPos_.x, kGroundY, landPos_.z };
}

void Player::OnStunEnd() {
	// 落下チェック
	if (mapCheck_ && mapCheck_->IsFall({ transform_.translate.x, transform_.translate.z })) {
		Character::Fall();
	}
}

void Player::SetWeapon(std::unique_ptr<Weapon> weapon) {
	// サブ武器に装備
	if (weapon_ && subWeapon_ == nullptr) {
		subWeapon_ = std::move(weapon);
		return;
	}

	// 両方持っているなら交換
	if (weapon_ && subWeapon_) {
		itemManager_->Drop(transform_.translate, std::move(weapon_));
	}

	// 装備
	weapon_ = std::move(weapon);
}

void Player::ClearWeapons() {
	weapon_.reset();
	subWeapon_.reset();
}

void Player::AddPassive(std::unique_ptr<Passive> passive) {
	Sprite* sprite = passive->GetSprite();
	int index = int(passives_.size());
	sprite->SetPosition({ kPassiveIconStartX + kPassiveIconSpacing * index, sprite->GetSize().y / 2.0f }); // 画面上位置の押し出し

	passives_.push_back(std::move(passive));
}

void Player::RefreshPassives() {
	for (auto& p : passives_) {
		// 削除・名前変更されたものは、持っている間は今のデータのまま
		if (auto data = PassiveCatalog::Find(p->GetData().key)) { p->SetData(std::move(data)); }
	}
}

PlayerState Player::GetCurrentState() const {
	if (actionState_) {
		return actionState_->GetCurrentState();
	} else {
		return PlayerState::Idle;
	}
}
