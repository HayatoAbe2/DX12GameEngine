#include "AttackRunner.h"
#include "Objects/Bullet/BulletManager.h"
#include "Objects/Character/Character.h"
#include "Objects/DamageArea/DamageAreaManager.h"
#include "RunRandom/RunRandom.h"
#include "Sound/SePlayer.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	constexpr float kPi = std::numbers::pi_v<float>;
	constexpr float kDegToRad = kPi / 180.0f;

	Vector2 ToDirection(float angle) { return { std::cos(angle), std::sin(angle) }; }
}

void AttackRunner::Start(std::shared_ptr<const AttackData> attack, const Vector2& lockedDirection, const Vector2& lockedTarget, float damageRate) {
	attack_ = std::move(attack);
	firedCounts_.assign(attack_ ? attack_->shots.size() : 0, 0);
	time_ = 0.0f;
	damageRate_ = damageRate;
	lockedDirection_ = lockedDirection;
	lockedTarget_ = lockedTarget;
}

void AttackRunner::Update(float deltaTime, const AttackContext& context) {
	if (!attack_) { return; }

	bool fired = false;
	bool finished = true;
	for (size_t i = 0; i < attack_->shots.size(); ++i) {
		const AttackShot& shot = attack_->shots[i];
		int& count = firedCounts_[i];
		// 間隔が1フレームより短いときは、同じフレームで追いつくまで撃つ
		while (count < shot.repeatCount && time_ >= shot.startTime + shot.interval * float(count)) {
			Fire(shot, count, context);
			++count;
			if (shot.UsesBullet()) { fired = true; }
		}
		if (count < shot.repeatCount) { finished = false; }
	}
	time_ += deltaTime;

	// 弾の効果音(同じフレームに重なっても1回だけ)
	if (fired) { SePlayer::Play(L"Resources/Sounds/SE/shoot.mp3"); }
	if (finished) { Stop(); }
}

void AttackRunner::Fire(const AttackShot& shot, int index, const AttackContext& context) const {
	const Vector2 position = ToXZ(context.user->GetTransform().translate);
	const Vector2 target = shot.aim == ShotAim::Locked ? lockedTarget_ : context.target;

	// 狙う向き
	float direction = 0.0f;
	if (shot.aim != ShotAim::Fixed) {
		Vector2 aim = shot.aim == ShotAim::Locked ? lockedDirection_ : target - position;
		if (Length(aim) <= 0.0f) { aim = lockedDirection_; } // 相手と重なっている
		direction = std::atan2(aim.y, aim.x);
	}
	direction += (shot.angle + shot.angleStep * float(index)) * kDegToRad;

	BulletData bullet = shot.bullet;
	bullet.speed = (std::max)(bullet.speed + shot.speedStep * float(index), kMinBulletSpeed);
	bullet.damage *= damageRate_;
	if (bullet.traits.onHitAnything.explode) { bullet.traits.onHitAnything.explode->damage *= damageRate_; }

	std::visit([&](const auto& shape) { Emit(shape, bullet, direction, target, context); }, shot.shape);
}

void AttackRunner::Emit(const RingShape& shape, const BulletData& bullet, float direction, const Vector2&, const AttackContext& context) const {
	const float step = 2.0f * kPi / float(shape.count);
	for (int i = 0; i < shape.count; ++i) {
		AddBullet(bullet, direction + step * float(i), context);
	}
}

void AttackRunner::Emit(const FanShape& shape, const BulletData& bullet, float direction, const Vector2&, const AttackContext& context) const {
	if (shape.count == 1) {
		AddBullet(bullet, direction, context);
		return;
	}
	const float angle = shape.angle * kDegToRad;
	const float step = angle / float(shape.count - 1);
	for (int i = 0; i < shape.count; ++i) {
		AddBullet(bullet, direction - angle * 0.5f + step * float(i), context);
	}
}

void AttackRunner::Emit(const ScatterShape& shape, const BulletData& bullet, float direction, const Vector2&, const AttackContext& context) const {
	const float half = shape.angle * kDegToRad * 0.5f;
	for (int i = 0; i < shape.count; ++i) {
		AddBullet(bullet, direction + RunRandom::Get().Float(RandomStream::AI, -half, half), context);
	}
}

void AttackRunner::Emit(const AreaShape& shape, const BulletData& bullet, float direction, const Vector2& target, const AttackContext& context) const {
	DamageAreaManager* damageAreaManager = context.bulletManager->GetDamageAreaManager();
	if (!damageAreaManager) { return; }

	DamageAreaParam param;
	param.circle = { shape.radius, target };
	param.team = context.user->GetTeam();
	param.damage = bullet.damage;
	param.delay = shape.delay;
	param.duration = shape.duration;
	param.hitInterval = shape.hitInterval;
	param.showWarning = true;
	param.explodeOnActive = true;
	param.color = bullet.color;
	if (shape.lobHeight > 0.0f) {
		const Vector2 start = ToXZ(context.user->GetTransform().translate) + ToDirection(direction) * kMuzzleDistance;
		param.showLob = true;
		param.lobStart = { start.x, kMuzzleHeight, start.y };
		param.lobHeight = shape.lobHeight;
		param.lobRadius = bullet.radius;
	}
	param.statusStack = bullet.traits.onHitEnemy.GetStatusStack();
	param.source = bullet.source;
	param.owner = context.user->GetLogName();
	damageAreaManager->AddArea(param, param.team);
}

void AttackRunner::Emit(const SummonShape& shape, const BulletData&, float, const Vector2&, const AttackContext& context) const {
	if (context.summon && context.summon(shape)) { SePlayer::Play(L"Resources/Sounds/SE/warp.mp3"); }
}

void AttackRunner::AddBullet(const BulletData& bullet, float direction, const AttackContext& context) const {
	const Vector2 dir = ToDirection(direction);
	const Vector2 position = ToXZ(context.user->GetTransform().translate) + dir * (kMuzzleDistance + bullet.radius);
	context.bulletManager->AddBullet(std::make_unique<Bullet>(position, dir, bullet, context.user));
}
