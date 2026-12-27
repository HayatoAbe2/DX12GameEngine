#include "Enemy.h"
#include "RunRandom/RunRandom.h"
#include "UI/UISettings.h"
#include "Map/MapCheck.h"
#include "EnemyStatus.h"
#include "Objects/Character/Player/Player.h"
#include "UI/DamagePopup/DamagePopupUI.h"
#include "Objects/Character/Enemy/EnemyTuning.h"
#include "RunLogger/RunLogger.h"

#include "Objects/Character/Enemy/EnemyActionState/EnemyApproach/EnemyApproach.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyAttack/EnemyAttack.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyIdle/EnemyIdle.h"

#include <algorithm>

namespace {
	constexpr float kFramesPerSecond = 60.0f;	// スタン時間(フレーム)を秒にする
	constexpr Vector4 kHitColor = { 1.0f, 0.2f, 0.2f, 1.0f };	// 被弾したときの色
}

Enemy::Enemy(std::unique_ptr<Model> model, std::unique_ptr<Model> shadowModel, Vector3 pos, EnemyStatus status, EnemyAnimator::Animations animations, float attackFireTime) {
	status_ = status;
	maxHp_ = status_.hp;
	hp_ = status_.hp;
	if (status_.isFixed) { status_.moveSpeed = 0.0f; }
	baseMoveSpeed_ = status_.moveSpeed;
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

	// 状態異常(スタン中・攻撃中も時間が進む)
	target_ = player;
	UpdateStatusEffects();
	// 被弾の赤が出ている間は色を変えない(終わると元の色に戻るので、そのあと付け直す)
	if (hitColorTimer_.GetState() != TimerState::Running) { statusEffects_.ApplyTint(*model_); }

	// アニメーション(攻撃・被弾のあとに通常へ戻す、死亡の完了待ち)。凍っている間は止める
	if (!IsFrozen()) { animator_.Update(); }

	// 死亡演出中は動かない(アニメーションが終わったら IsRemovable になる)
	if (isDead_) { return; }

	// 現在の反応状態
	if (reaction_) {
		auto* activeReaction = reaction_.get();
		if (activeReaction && activeReaction->Update(this) && reaction_.get() == activeReaction) reaction_.reset();
		return;
	}

	// 凍っている間は、移動も攻撃もしない(攻撃の待ち時間・バーストの続きも止まる)
	if (IsFrozen()) {
		velocity_ = { 0.0f, 0.0f, 0.0f };
		return;
	}

	auto& ctx = GameContext::GetInstance();

	// HPに合わせて攻撃の段階を進める(実行中の攻撃は最後まで続け、終わってから進む)
	if (!attackRunner_.IsRunning()) { UpdateAttackPhase(); }

	// 現在Stateの行動
	currentState_->Update(this, player, mapCheck, bulletManager);
	velocity_ = currentState_->GetVelocity() * ctx.GetDeltatime();
	if (nextState_) {
		currentState_ = std::move(nextState_);
		nextState_ = nullptr;
	}

	// 減速・凍結で遅くなる
	velocity_ *= statusEffects_.GetMoveSpeedRate();

	// 速度をもとに移動
	Vector2 pos = { transform_.translate.x, transform_.translate.z };
	pos.x += velocity_.x;
	mapCheck->ResolveCollisionX(pos, status_.radius, status_.canFly);
	pos.y += velocity_.z;
	mapCheck->ResolveCollisionY(pos, status_.radius, status_.canFly);

	transform_.translate.x = pos.x;
	transform_.translate.z = pos.y;
}

StatusTarget Enemy::GetStatusTarget() const {
	switch (rank_) {
	case EnemyRank::Elite: return StatusTarget::EliteEnemy;
	case EnemyRank::Boss:  return StatusTarget::BossEnemy;
	default:               return StatusTarget::NormalEnemy;
	}
}

void Enemy::TakeStatusDamage(float damage, const std::string& source) {
	if (isDead_) { return; }

	DamagePopupUI::Spawn(transform_.translate, damage, DamagePopupUI::Kind::Burn);
	const float hpBefore = status_.hp;
	status_.hp -= damage;
	RunLogger::Get().DealDamage(source, hpBefore - (std::max)(status_.hp, 0.0f));

	if (status_.hp <= 0) {
		isDead_ = true;
		StartDeath();
		// 状態異常で倒しても撃破時の効果を出す
		if (target_) { target_->OnEliminate(ToXZ(transform_.translate), false); }
		return;
	}

	// 待機状態なら発見させる
	if (dynamic_cast<EnemyIdle*>(currentState_.get())) {
		currentState_ = std::make_unique<EnemyApproach>();
	}
}

void Enemy::DrawStatusUI() {
	if (appierTimer_.GetState() == TimerState::Running) { return; }
	Character::DrawStatusUI();
}

void Enemy::SetAttackPhases(const std::vector<AttackPhase>& phases, float damageRate) {
	attackSelector_.Start(phases);
	attackDamageRate_ = damageRate;
}

bool Enemy::UpdateAttackPhase() {
	if (!attackSelector_.UpdatePhase(status_.hp, maxHp_)) { return false; }
	status_.moveSpeed = baseMoveSpeed_ * attackSelector_.GetMoveSpeedRate();
	return true;
}

void Enemy::StartAttackWait() {
	// 待っている途中で壁越しになって中断していたら、続きから待つ
	if (!CanAttack() || attackCoolTimer_.GetState() == TimerState::Running) { return; }
	attackCoolTimer_.Start(RollFirstAttackWait());
}

float Enemy::RollFirstAttackWait() const {
	const float waitTime = attackSelector_.GetAttack()->waitTime * attackSelector_.GetWaitTimeRate();
	// 強敵・ボスは撃つ前に倒されることがないので、通常の待ち時間のまま
	if (rank_ != EnemyRank::Normal) { return waitTime; }

	const EnemyTuning& tuning = EnemyTuning::Get();
	const auto [rateMin, rateMax] = std::minmax({ tuning.firstAttackWaitRateMin, tuning.firstAttackWaitRateMax });
	const float rate = RunRandom::Get().Float(RandomStream::AI, rateMin, rateMax);
	// 予備動作の時間は必ず残す
	return (std::max)(waitTime * rate, tuning.attackWindupTime);
}

float Enemy::GetAttackMoveRate() const {
	return CanAttack() ? attackSelector_.GetAttack()->moveSpeedRate : 1.0f;
}

void Enemy::UpdateRunningAttack(const Vector2& target, BulletManager* bulletManager) {
	if (!attackRunner_.IsRunning()) { return; }

	attackRunner_.Update(GameContext::GetInstance().GetDeltatime(), { this, target, bulletManager,
		[this](const SummonShape& shape) { return summon_ && summon_(*this, shape); } });

	if (attackRunner_.IsRunning()) {
		// 長い攻撃の間は、攻撃アニメーションを繰り返す
		if (animator_.GetCurrent() == EnemyAnimations::Idle) { animator_.PlayAttack(0.0f); }
		return;
	}

	// 終わったので次の攻撃へ(段階が進んだら、その段階の攻撃になる)
	const float waitTime = attackSelector_.GetAttack()->waitTime;
	if (!UpdateAttackPhase()) { attackSelector_.SelectNext(); }
	attackCoolTimer_.Start(waitTime * attackSelector_.GetWaitTimeRate());
}

bool Enemy::HasAttackLine(const MapCheck* mapCheck, const Vector3& target) const {
	return status_.isFixed || mapCheck->EnemyCanSeePlayer(transform_.translate, target);
}

void Enemy::Attack() {
	// 攻撃の手段なし/クールタイム中
	if (!CanAttack() || attackCoolTimer_.GetState() == TimerState::Running) {
		return;
	}

	// 攻撃を始める(次の更新から UpdateRunningAttack で進む)
	attackRunner_.Start(attackSelector_.GetAttack(), attackDir_, attackTarget_, attackDamageRate_);

	// 攻撃アニメーション
	if (!attackAnimationStarted_ || animator_.GetCurrent() != EnemyAnimations::Attack) {
		// 先に再生できていない(タイミング未設定・被弾で中断など)ときは、弾が出るタイミングから再生
		animator_.PlayAttack(0.0f);
	}
	// 次の弾に向けて、また先に再生できるようにする
	attackAnimationStarted_ = false;
}

void Enemy::UpdateAttackAnimation() {
	if (attackAnimationStarted_ || !CanAttack() || !animator_.HasAttackFireTime()) { return; }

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
	if (!IsFrozen() || isDead_) {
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
	if (status_.traits.contactDamage && !IsFrozen() && appierTimer_.GetState() != TimerState::Running && UISettings::ShowMarkers()) {
		hitboxDisplay_->Update(radius_, ToXZ(transform_.translate));
		hitboxDisplay_->Draw();
	}

	// 状態異常(燃えている間の炎の粒)
	statusEffects_.DrawParticle();
}

void Enemy::StartDeath() {
	// 落下中は死亡アニメーションを使わない(落下が終わったら取り除かれる)
	if (GetCurrentReaction() == CharacterReactionState::Fall) { return; }

	// 攻撃を止めて、その場で死亡アニメーションを再生する
	attackCoolTimer_.Reset();
	attackRunner_.Stop();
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
			Vector2 knockbackVelocity{};
			if (!status_.isFixed) { knockbackVelocity = Normalize(ToXZ(model_->GetTransform().translate) - from) * knockback; }

			// 行動不能
			Character::Stun(stunFrames / kFramesPerSecond, knockbackVelocity);
		}

		// 待機状態なら発見させる
		if (dynamic_cast<EnemyIdle*>(currentState_.get())) {
			currentState_ = std::make_unique<EnemyApproach>();
		}

		// 被弾アニメーション(凍っている間は姿勢を変えない)
		if (!IsFrozen()) { animator_.Play(EnemyAnimations::Hit); }
	}

	// ダメージを受けたら赤くする(マテリアルごとに色だけ変える)
	for (auto& mat : model_->GetMaterials()) {
		MaterialData data = mat->GetData();
		data.color = kHitColor;
		mat->SetData(data);
	}
	hitColorTimer_.Start(tuning.hitFlashTime);
}