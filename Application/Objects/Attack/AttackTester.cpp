#include "AttackTester.h"
#include "HitboxDisplay/HitboxDisplay.h"
#include "Objects/Bullet/BulletManager.h"
#include "Objects/Character/Character.h"
#include <algorithm>

// 撃つ役。位置と陣営だけを使う(当たり判定には参加しない)
class AttackTester::Shooter final : public Character {
public:
	Shooter() {
		team_ = Team::Enemy;
		SetLogName("試し撃ち");
		hitboxDisplay_ = std::make_unique<HitboxDisplay>(team_);
	}

	void DrawMarker() {
		hitboxDisplay_->Update(radius_, ToXZ(transform_.translate));
		hitboxDisplay_->Draw();
	}

private:
	StatusTarget GetStatusTarget() const override { return StatusTarget::NormalEnemy; }
	void TakeStatusDamage(float, const std::string&) override {}
};

AttackTester::AttackTester() : shooter_(std::make_unique<Shooter>()) {}
AttackTester::~AttackTester() = default;

void AttackTester::Stop() {
	runner_.Stop();
	isStartRequested_ = false;
	isActive_ = false;
	waitTimer_ = 0.0f;
}

void AttackTester::Update(float deltaTime, const Vector2& target, BulletManager* bulletManager) {
	if (isStartRequested_) {
		Stop();
		isActive_ = true;
		shooter_->SetPosition(target + Vector2{ 0.0f, settings_.distance });
	}
	if (!isActive_) { return; }

	if (!runner_.IsRunning()) {
		waitTimer_ -= deltaTime;
		if (waitTimer_ > 0.0f || !StartAttack(target)) { return; }
	}

	runner_.Update(deltaTime, { shooter_.get(), target, bulletManager });

	if (!runner_.IsRunning() && !settings_.isRepeat) { isActive_ = false; }
}

bool AttackTester::StartAttack(const Vector2& target) {
	const std::shared_ptr<const AttackData> source = source_ ? source_() : nullptr;
	if (!source) { return false; }

	auto attack = std::make_shared<AttackData>(*source);
	if (settings_.noDamage) {
		// 弾のダメージは倍率で0にする。炎上は後からダメージになるので外す
		for (AttackShot& shot : attack->shots) { shot.bullet.traits.onHitEnemy.burn.reset(); }
	}
	waitTimer_ = (std::max)(attack->waitTime, kMinWaitTime);

	const Vector2 toTarget = target - ToXZ(shooter_->GetTransform().translate);
	const Vector2 direction = Length(toTarget) > 0.0f ? Normalize(toTarget) : Vector2{ 0.0f, -1.0f };
	runner_.Start(std::move(attack), direction, target, settings_.noDamage ? 0.0f : 1.0f);
	return true;
}

void AttackTester::DrawTransparent() {
	if (isActive_) { shooter_->DrawMarker(); }
}
