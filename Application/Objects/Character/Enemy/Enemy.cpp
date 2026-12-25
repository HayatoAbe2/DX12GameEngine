#include "Enemy.h"
#include "RunRandom/RunRandom.h"
#include "UI/UISettings.h"
#include "Map/MapCheck.h"
#include "EnemyStatus.h"
#include "Objects/Character/Player/Player.h"
#include "UI/DamagePopup/DamagePopupUI.h"
#include "Tuning/CharacterTuning.h"
#include "RunLogger/RunLogger.h"

#include "Objects/Character/Enemy/EnemyActionState/EnemyApproach/EnemyApproach.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyAttack/EnemyAttack.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyIdle/EnemyIdle.h"

#include <algorithm>
#include <numbers>
#include <cmath>

namespace {
	constexpr float kFramesPerSecond = 60.0f;	// スタン時間(フレーム)を秒にする
	constexpr Vector4 kHitColor = { 1.0f, 0.2f, 0.2f, 1.0f };	// 被弾したときの色
}

Enemy::Enemy(std::unique_ptr<Model> model, std::unique_ptr<Model> shadowModel, Vector3 pos, EnemyStatus status, std::vector<std::unique_ptr<Weapon>> rWeapons, WeaponSwitch weaponSwitch, EnemyAnimator::Animations animations, float attackFireTime) {
	status_ = status;
	maxHp_ = status_.hp;
	hp_ = status_.hp;
	radius_ = status_.radius;
	canFly_ = status_.canFly;
	team_ = Team::Enemy;

	model_ = std::move(model);
	model_->SetTranslate(pos);
	transform_.translate = pos;

	shadowModel_ = std::move(shadowModel);
	auto matData = shadowModel_->GetMaterial(0)->GetData();
	matData.color = { 0,0,0,1 };
	shadowModel_->GetMaterial(0)->SetData(matData);

	weapons_ = std::move(rWeapons);
	if (!weapons_.empty()) {
		currentWeapon_ = weapons_[0].get();
	}

	// 武器切り替えまでの攻撃回数
	weaponSwitch_ = weaponSwitch;
	weaponSwitch_.minAttacks = max(1, weaponSwitch_.minAttacks);
	weaponSwitch_.maxAttacks = max(weaponSwitch_.minAttacks, weaponSwitch_.maxAttacks);
	remainingAttacks_ = RollAttackCount();

	// アニメーション(モデルと影の両方に設定する)
	animator_.Initialize(animations, [this](const std::shared_ptr<Animation>& animation, bool blend, float startTime) {
		for (Model* model : { model_.get(), shadowModel_.get() }) {
			if (blend && model->IsUseAnimation()) {
				// 同じアニメーション(連続攻撃など)でも最初から再生し直す
				model->ChangeAnimation(animation, kAnimationBlendTime, startTime, true);
			} else {
				model->SetAnimation(animation, startTime);
			}
		}
	}, attackFireTime);

	// 初期State
	currentState_ = std::make_unique<EnemyIdle>();

	const EnemyTuning& tuning = EnemyTuning::Get();

	// 出現演出の間動かない
	appearTime_ = tuning.appearTime;
	appierTimer_.Start(appearTime_);

	weight_ = tuning.weight;

	// ヒット範囲表示
	hitboxDisplay_ = std::make_unique<HitboxDisplay>(team_);

}

void Enemy::Update(MapCheck* mapCheck, Player* player, BulletManager* bulletManager) {
	mapCheck_ = mapCheck;
	// 出現完了までは動かない
	if (appierTimer_.GetState() == TimerState::Running) {
		appierTimer_.Update();

		if (appierTimer_.GetState() == TimerState::Finished) {
			transform_.translate.y = 0;
			appierTimer_.Reset();
		} else {
			return;
		}
	}

	prePos_ = transform_.translate;

	if (hitColorTimer_.GetState() == TimerState::Running) {
		hitColorTimer_.Update();
		if (hitColorTimer_.GetState() == TimerState::Finished) {

			// 色を元に戻す(ライティンググループは今の設定のまま。初期値に戻すと暗くなる)
			auto mat = model_->GetMaterials();
			auto& defaultMat = model_->GetData()->defaultMaterials_;
			for (int i = 0; i < int(mat.size()) && i < int(defaultMat.size()); ++i) {
				MaterialData data = defaultMat[i]->GetData();
				data.lightingGroup = mat[i]->GetData().lightingGroup;
				mat[i]->SetData(data);
			}
			hitColorTimer_.Reset();
		}
	}
	slowTimer_.Update();

	// 炎上(スタン中・攻撃中も燃え続ける)
	UpdateBurn(player);
	// 凍結(スタン中も時間が進む)
	UpdateFreeze();
	UpdateFreezeTint();

	// アニメーション(攻撃・被弾のあとに通常へ戻す、死亡の完了待ち)。凍っている間は止める
	if (!freeze_.IsFrozen()) { animator_.Update(); }

	// 死亡演出中は動かない(アニメーションが終わったら IsRemovable になる)
	if (isDead_) { return; }

	// 現在の反応状態
	if (reaction_) {
		auto* activeReaction = reaction_.get();
		if (activeReaction && activeReaction->Update(this) && reaction_.get() == activeReaction) reaction_.reset();
		return;
	}

	// 凍っている間は、移動も攻撃もしない(攻撃の待ち時間・バーストの続きも止まる)
	if (freeze_.IsFrozen()) {
		velocity_ = { 0.0f, 0.0f, 0.0f };
		return;
	}

	auto& ctx = GameContext::GetInstance();

	// 現在Stateの行動
	currentState_->Update(this, player, mapCheck, bulletManager);
	velocity_ = currentState_->GetVelocity() * ctx.GetDeltatime();
	if (nextState_) {
		currentState_ = std::move(nextState_);
		nextState_ = nullptr;
	}

	if (slowTimer_.GetState() == TimerState::Running) {
		velocity_ *= EnemyTuning::Get().slowSpeedRate;
	}
	// 凍結のスタックが溜まるほど遅くなる
	velocity_ *= freeze_.GetMoveSpeedRate(StatusTuning::Get().freezeMinSpeedRate);

	// 速度をもとに移動
	Vector2 pos = { transform_.translate.x, transform_.translate.z };
	pos.x += velocity_.x;
	mapCheck->ResolveCollisionX(pos, status_.radius, status_.canFly);
	pos.y += velocity_.z;
	mapCheck->ResolveCollisionY(pos, status_.radius, status_.canFly);

	transform_.translate.x = pos.x;
	transform_.translate.z = pos.y;

	if (currentWeapon_) {
		currentWeapon_->SetTarget(attackTarget_); // バーストの2発目以降もプレイヤーの位置に置く
		currentWeapon_->Update(transform_.translate, attackDir_, bulletManager, this);
	}
}

void Enemy::Slow() {
	slowTimer_.Start(EnemyTuning::Get().slowTime);
}

float Enemy::GetBurnThreshold() const {
	const StatusTuning& tuning = StatusTuning::Get();
	switch (rank_) {
	case EnemyRank::Elite: return tuning.burnThresholdElite;
	case EnemyRank::Boss:  return tuning.burnThresholdBoss;
	default:               return tuning.burnThresholdNormal;
	}
}

bool Enemy::AddBurnBuildup(float amount, const BurnParam& param) {
	if (isDead_ || !IsCollidable()) { return false; }
	if (!burn_.AddBuildup(amount, GetBurnThreshold(), param)) { return false; }

	// 初めて燃えたときに炎の粒を作る
	if (!burnParticle_) {
		auto& asset = GameContext::GetInstance().Asset();
		burnParticle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kBurnParticleNum);
		burnParticle_->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
	}
	burnEmitTimer_ = 0.0f;
	return true;
}

void Enemy::UpdateBurn(Player* player) {
	auto& ctx = GameContext::GetInstance();
	const float dt = ctx.GetDeltatime();
	if (burnParticle_) { burnParticle_->Update(); }

	// 死亡演出中・落下中は燃やさない
	if (isDead_ || !IsCollidable()) {
		burn_.Clear();
		return;
	}

	const StatusTuning& tuning = StatusTuning::Get();
	const float damage = burn_.Update(dt, tuning.burnDecayDelay, tuning.burnDecaySpeed);
	if (damage > 0.0f) {
		StatusDamage(damage, player, "炎上");
	}

	// 燃えている間は体から炎の粒が昇る
	if (burn_.IsBurning() && burnParticle_) {
		burnEmitTimer_ -= dt;
		while (burnEmitTimer_ <= 0.0f) {
			burnEmitTimer_ += kBurnEmitInterval;
			const float angle = ctx.RandomFloat(0.0f, std::numbers::pi_v<float> * 2.0f);
			const float r = ctx.RandomFloat(0.0f, radius_);
			const float s = ctx.RandomFloat(kBurnParticleSizeMin, kBurnParticleSizeMax);
			ParticleEmitParam p;
			p.transform = { Vector3{ s, s, s }, {}, transform_.translate + Vector3{ std::cos(angle) * r, kBurnParticleHeight, std::sin(angle) * r } };
			p.velocity = Vector3{ 0.0f, ctx.RandomFloat(kBurnParticleRiseMin, kBurnParticleRiseMax), 0.0f } * (1.0f / kFramesPerSecond);
			p.drag = 1.0f;
			p.color = kBurnParticleColor;
			p.lifeTime = ctx.RandomInt(kBurnParticleLifeMin, kBurnParticleLifeMax);
			p.endScale = 0.0f;
			burnParticle_->Emit(p);
		}
	}
}

float Enemy::GetFreezeThreshold() const {
	const StatusTuning& tuning = StatusTuning::Get();
	switch (rank_) {
	case EnemyRank::Elite: return tuning.freezeThresholdElite;
	case EnemyRank::Boss:  return tuning.freezeThresholdBoss;
	default:               return tuning.freezeThresholdNormal;
	}
}

bool Enemy::AddFreezeStack(float amount) {
	if (isDead_ || !IsCollidable()) { return false; }
	return freeze_.AddStack(amount, GetFreezeThreshold(), StatusTuning::Get().freezeDuration);
}

void Enemy::UpdateFreeze() {
	// 死亡演出中・落下中は凍らせない(死亡アニメーション・落下が止まらないように)
	if (isDead_ || !IsCollidable()) {
		freeze_.Clear();
		return;
	}
	const StatusTuning& tuning = StatusTuning::Get();
	freeze_.Update(GameContext::GetInstance().GetDeltatime(), tuning.freezeDecayDelay, tuning.freezeDecaySpeed);
}

void Enemy::UpdateFreezeTint() {
	// 被弾の赤が出ている間は変えない(終わると元の色に戻るので、そのあと付け直す)
	if (hitColorTimer_.GetState() == TimerState::Running) { return; }

	const bool isFrozen = freeze_.IsFrozen();
	const float strength = isFrozen ? 1.0f : freeze_.GetStackRate();
	if (strength <= 0.0f && !isFreezeTinted_) { return; }
	isFreezeTinted_ = strength > 0.0f;

	// 溜まっている間は、元の色に強さに応じて青を掛ける(強さ0なら元の色に戻る)
	// 凍っている間は、テクスチャを外して氷の色で塗る(青を掛けるだけだと、赤やオレンジの敵が黒っぽくなる)
	auto mat = model_->GetMaterials();
	auto& defaultMat = model_->GetData()->defaultMaterials_;
	for (int i = 0; i < int(mat.size()) && i < int(defaultMat.size()); ++i) {
		const Vector4 base = defaultMat[i]->GetData().color;
		MaterialData data = mat[i]->GetData();
		if (isFrozen) {
			data.useTexture = 0;
			data.color = { kFrozenColor.x, kFrozenColor.y, kFrozenColor.z, base.w };
		} else {
			data.useTexture = defaultMat[i]->GetData().useTexture;
			data.color = {
				base.x * Lerp(1.0f, kFreezeBuildupColor.x, strength),
				base.y * Lerp(1.0f, kFreezeBuildupColor.y, strength),
				base.z * Lerp(1.0f, kFreezeBuildupColor.z, strength),
				base.w
			};
		}
		mat[i]->SetData(data);
	}
}

void Enemy::StatusDamage(float damage, Player* player, const std::string& source) {
	if (isDead_) { return; }

	DamagePopupUI::Spawn(transform_.translate, damage, DamagePopupUI::Kind::Burn);
	const float hpBefore = status_.hp;
	status_.hp -= damage;
	RunLogger::Get().DealDamage(source, hpBefore - (std::max)(status_.hp, 0.0f));

	if (status_.hp <= 0) {
		isDead_ = true;
		StartDeath();
		// 状態異常で倒しても撃破時の効果を出す
		if (player) { player->OnEliminate(ToXZ(transform_.translate)); }
		return;
	}

	// 待機状態なら発見させる
	if (dynamic_cast<EnemyIdle*>(currentState_.get())) {
		currentState_ = std::make_unique<EnemyApproach>();
	}
}

void Enemy::DrawStatusUI() {
	if (isDead_ || appierTimer_.GetState() == TimerState::Running) { return; }
	statusIcon_.Draw(transform_.translate, radius_, burn_, freeze_);
}

int Enemy::RollAttackCount() const {
	if (weaponSwitch_.minAttacks == weaponSwitch_.maxAttacks) { return weaponSwitch_.minAttacks; }
	return RunRandom::Get().Int(RandomStream::AI, weaponSwitch_.minAttacks, weaponSwitch_.maxAttacks);
}

void Enemy::Attack(BulletManager* bulletManager) {
	// 武器なし/クールタイム中
	if (!currentWeapon_ || attackCoolTimer_.GetState() == TimerState::Running) {
		return;
	}

	// 武器が複数あるなら、規定回数攻撃したら切り替え
	if (weapons_.size() > 1 && remainingAttacks_ <= 0) {
		weaponIndex_ = (weaponIndex_ + 1) % int(weapons_.size());
		currentWeapon_ = weapons_[weaponIndex_].get();
		remainingAttacks_ = RollAttackCount();
	}
	--remainingAttacks_;

	// 攻撃してクールタイム設定
	currentWeapon_->SetTarget(attackTarget_);
	float time = currentWeapon_->Trigger(model_->GetTransform().translate, attackDir_, bulletManager, this);
	attackCoolTimer_.Start(time);

	// 攻撃アニメーション
	if (!attackAnimationStarted_ || animator_.GetCurrent() != EnemyAnimations::Attack) {
		// 先に再生できていない(タイミング未設定・被弾で中断など)ときは、弾が出るタイミングから再生
		animator_.PlayAttack(0.0f);
	}
	// 次の弾に向けて、また先に再生できるようにする
	attackAnimationStarted_ = false;
}

void Enemy::UpdateAttackAnimation() {
	if (attackAnimationStarted_ || !currentWeapon_ || !animator_.HasAttackFireTime()) { return; }

	// 次の弾が出るまでの時間
	float timeUntilFire = 0.0f;
	if (attackCoolTimer_.GetState() == TimerState::Running) {
		timeUntilFire = attackCoolTimer_.GetRemaining();
	}

	// 弾が出る瞬間に、アニメーションの指定のタイミングが来るように再生し始める
	if (timeUntilFire <= animator_.GetAttackLeadTime()) {
		animator_.PlayAttack(timeUntilFire);
		attackAnimationStarted_ = true;
	}
}

void Enemy::OnStunEnd() {
	if (!status_.canFly && mapCheck_ && mapCheck_->IsFall({ transform_.translate.x, transform_.translate.z })) {
		Character::Fall();
	}
}

void Enemy::OnFallEnd() {
	isDead_ = true;
	hasFallen_ = true;
}

void Enemy::DrawOutline() {
	auto& render = GameContext::GetInstance().Render();

	// アウトライン描画
	render.DrawModel(model_.get());
}

void Enemy::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	model_->SetTransform(transform_);
	// 凍っている間は、その姿勢のまま止める(倒したときは死亡アニメーションを動かす)
	if (!freeze_.IsFrozen() || isDead_) {
		model_->Update();
		shadowModel_->Update(); // 影も同じアニメーションで動かす
	}
	// 影描画
	if (GetCurrentReaction() != CharacterReactionState::Fall) {
		Transform shadowTransform = model_->GetTransform();
		shadowTransform.scale.y = 0.0f;
		shadowTransform.translate.y = kShadowOffsetY;
		shadowModel_->SetTransform(shadowTransform);
		render.DrawModel(shadowModel_.get());
	}

	if (appierTimer_.GetState() == TimerState::Running) {
		float r = appearTime_ > 0.0f ? appierTimer_.GetRemaining() / appearTime_ : 0.0f;
		Vector3 t = model_->GetTransform().translate;
		t.y = -r * r * r * kAppearSinkDepth;
		model_->SetTranslate(t);
	}
	render.DrawModel(model_.get());
}

void Enemy::DrawTransparent() {
	// 当たり判定表示(体当たりしてくる敵だけ。凍っている間は当たっても痛くないので出さない)
	if (status_.traits.contactDamage && !freeze_.IsFrozen() && appierTimer_.GetState() != TimerState::Running && UISettings::ShowMarkers()) {
		hitboxDisplay_->Update(radius_, ToXZ(transform_.translate));
		hitboxDisplay_->Draw();
	}

	// 燃えている間の炎の粒
	if (burnParticle_) {
		GameContext::GetInstance().Render().DrawParticle(burnParticle_.get(), BlendMode::Add);
	}
}

void Enemy::StartDeath() {
	// 落下中は死亡アニメーションを使わない(落下が終わったら取り除かれる)
	if (GetCurrentReaction() == CharacterReactionState::Fall) { return; }

	// 攻撃を止めて、その場で死亡アニメーションを再生する
	attackCoolTimer_.Reset();
	isAttacking_ = false;
	velocity_ = { 0.0f, 0.0f, 0.0f };
	animator_.Play(EnemyAnimations::Dead);
}

void Enemy::Hit(float damage, const Vector2& from, const float knockback) {
	// 死亡演出中・落下中は受け付けない
	if (isDead_ || !IsCollidable()) { return; }

	// 与えたダメージを表示
	DamagePopupUI::Spawn(transform_.translate, damage, DamagePopupUI::Kind::Dealt);

	const EnemyTuning& tuning = EnemyTuning::Get();
	status_.hp -= damage;
	if (status_.hp <= 0) {
		isDead_ = true;
		StartDeath();
	} else {
		// スタン時間(フレーム) = 基本 - 敵データの stunResist
		const float stunFrames = tuning.stunBaseFrames - status_.stunResist;
		if (stunFrames > 0.0f) {
			// ノックバック
			Vector2 knockbackVelocity = Normalize(ToXZ(model_->GetTransform().translate) - from) * knockback;

			// 行動不能
			Character::Stun(stunFrames / kFramesPerSecond, knockbackVelocity);
		}

		// 待機状態なら発見させる
		if (dynamic_cast<EnemyIdle*>(currentState_.get())) {
			currentState_ = std::make_unique<EnemyApproach>();
		}

		// 被弾アニメーション(凍っている間は姿勢を変えない)
		if (!freeze_.IsFrozen()) { animator_.Play(EnemyAnimations::Hit); }
	}

	// ダメージを受けたら赤くする(マテリアルごとに色だけ変える)
	for (auto& mat : model_->GetMaterials()) {
		MaterialData data = mat->GetData();
		data.color = kHitColor;
		mat->SetData(data);
	}
	hitColorTimer_.Start(tuning.hitFlashTime);
}