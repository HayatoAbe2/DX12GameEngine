#include "Bullet.h"
#include "BulletParticles.h"
#include "GameCommon.h"
#include "Objects/Character/Enemy/Enemy.h"
#include "Map/MapCheck.h"
#include <numbers>
#include <algorithm>
#include <cmath>
#include <limits>

Bullet::Bullet(const Vector2& pos, const Vector2& direction, const BulletData& data, Character* from) :
data_(data), user_(from){
	if (from) {
		team_ = from->GetTeam();
		data_.owner = from->GetLogName(); // ログ用
	}

	launchPos_ = pos;
	if (from) { launchUserPos_ = ToXZ(from->GetTransform().translate); }

	collider_.center = pos;
	collider_.radius = data_.radius;

	if (data_.traits.move.orbit) {
		Vector2 offset = direction;

		// angleを生成位置から決める
		data_.traits.move.orbit->angle = std::atan2(offset.y, offset.x);
	}

	velocity_ = direction * data_.speed;
	lifeTime_ = data_.lifeTime;

	// ブーメラン: 撃った速さから遅くなっていく
	if (data_.traits.move.boomerang) {
		data_.traits.move.boomerang->speed = data_.speed;
		data_.traits.move.boomerang->returning = false;
	}

	// 途中変化は速度を書き換えるので、速度を使わない動きの弾では使わない
	if (!data_.traits.move.orbit && !PassesThrough()) {
		changeRunner_.Start(data_.changes, direction);
	}

	prePos_ = pos;
}

void Bullet::OnAdded(BulletParticles* particles) {
	particles_ = particles;
	EmitMuzzleFlash();
}

namespace {
	// 1フレームあたりの時間(パーティクルはフレーム単位で動く)
	constexpr float kFrameTime = 1.0f / 60.0f;

	Vector4 MixWhite(const Vector4& color, float t) {
		return {
			color.x + (1.0f - color.x) * t,
			color.y + (1.0f - color.y) * t,
			color.z + (1.0f - color.z) * t,
			color.w
		};
	}
}

float Bullet::DrawHeight() const {
	// 小さい弾が床に埋まらないように
	return (std::max)(data_.radius, 0.5f);
}

Vector2 Bullet::MoveDirection() const {
	Vector2 move = collider_.center - prePos_;
	if (Length(move) > 0.0001f) { return Normalize(move); }
	if (Length(velocity_) > 0.0001f) { return Normalize(velocity_); }
	return { 1.0f, 0.0f };
}

void Bullet::EmitBody() {
	if (IsBeam()) {
		EmitBeam();
		return;
	}
	if (data_.traits.around.pull) { EmitPull(); }

	Vector3 pos = { collider_.center.x, DrawHeight(), collider_.center.y };
	const Vector4& color = data_.color;
	float r = data_.radius;

	// 外側のぼんやりした光
	{
		ParticleEmitParam p;
		p.transform = { Vector3{ r, r, r } * kGlowScale, {}, pos };
		p.color = { color.x, color.y, color.z, 0.8f };
		p.lifeTime = 1;
		particles_->Emit(p);
	}
	// 中心の明るい玉
	{
		ParticleEmitParam p;
		p.transform = { Vector3{ r, r, r } * kCoreScale, {}, pos };
		p.color = MixWhite(color, kCoreWhiteness);
		p.lifeTime = 1;
		particles_->Emit(p);
	}

	// 尾(前回の位置から今の位置までの間に並べて、速い弾でも途切れないように)
	if (hasTrailPrev_ && Length(pos - trailPrev_) < r * kMinTrailMove) { return; }
	if (hasTrailPrev_) {
		Vector3 diff = pos - trailPrev_;
		float distance = Length(diff);
		int count = std::clamp(int(std::ceil(distance / (std::max)(r * 0.8f, 0.05f))), 1, kMaxTrailPerFrame);
		for (int i = 0; i < count; ++i) {
			float t = float(i + 1) / float(count);
			ParticleEmitParam p;
			p.transform = { Vector3{ r, r, r } * kTrailScale, {}, trailPrev_ + diff * t };
			p.color = { color.x, color.y, color.z, 0.7f };
			p.lifeTime = kTrailLifeTime;
			p.endScale = 0.15f;
			particles_->Emit(p);
		}
	}
	trailPrev_ = pos;
	hasTrailPrev_ = true;
}

void Bullet::EmitBeam() {
	const float r = data_.radius;
	const Vector3 start = { prePos_.x, DrawHeight(), prePos_.y };
	const Vector3 end = { collider_.center.x, DrawHeight(), collider_.center.y };
	const Vector3 diff = end - start;
	const Vector4 core = MixWhite(data_.color, kCoreWhiteness);
	const int count = (std::max)(int(std::ceil(Length(diff) / (std::max)(r * kBeamInterval, 0.05f))), 1);

	ParticleEmitParam p;
	p.lifeTime = 1;
	for (int i = 0; i <= count; ++i) {
		const Vector3 pos = start + diff * (float(i) / float(count));
		p.transform = { Vector3{ r, r, r } * kGlowScale, {}, pos };
		p.color = { data_.color.x, data_.color.y, data_.color.z, kBeamGlowAlpha };
		particles_->Emit(p);
		p.transform = { Vector3{ r, r, r } * kCoreScale, {}, pos };
		p.color = { core.x, core.y, core.z, kBeamCoreAlpha };
		particles_->Emit(p);
	}
	// 終わりの光
	p.transform = { Vector3{ r, r, r } * kBeamEndScale, {}, end };
	p.color = { core.x, core.y, core.z, kBeamCoreAlpha };
	particles_->Emit(p);
}

void Bullet::EmitPull() {
	auto& ctx = GameContext::GetInstance();
	const Vector3 center = { collider_.center.x, DrawHeight(), collider_.center.y };
	for (int i = 0; i < kPullParticlePerFrame; ++i) {
		const float angle = ctx.RandomFloat(0.0f, 2.0f * std::numbers::pi_v<float>);
		const float distance = data_.traits.around.pull->radius * ctx.RandomFloat(0.5f, 1.0f);
		const Vector3 outward = { std::cos(angle), 0.0f, std::sin(angle) };
		const Vector3 side = { -outward.z, 0.0f, outward.x };
		const float inSpeed = distance / float(kPullParticleLifeTime);

		ParticleEmitParam p;
		p.transform = { Vector3{ kPullParticleSize, kPullParticleSize, kPullParticleSize }, {}, center + outward * distance };
		// 横への流れは、途中で逆向きの加速で戻して、中心に集める
		p.velocity = outward * -inSpeed + side * (inSpeed * kPullSwirl);
		p.acceleration = side * (-2.0f * inSpeed * kPullSwirl / float(kPullParticleLifeTime));
		p.color = MixWhite(data_.color, 0.3f);
		p.lifeTime = kPullParticleLifeTime;
		p.endScale = 0.3f;
		particles_->Emit(p);
	}
}

void Bullet::EmitSplash(int count, float power) {
	auto& ctx = GameContext::GetInstance();
	Vector3 pos = { collider_.center.x, DrawHeight(), collider_.center.y };
	const Vector4& color = data_.color;
	float r = (std::max)(data_.radius, 0.15f);

	// 当たった面から跳ね返るように、進行方向の逆側を中心に広げる
	Vector2 back = -MoveDirection();
	float baseAngle = std::atan2(back.y, back.x);

	for (int i = 0; i < count; ++i) {
		float angle = baseAngle + ctx.RandomFloat(-1.4f, 1.4f);
		float speed = ctx.RandomFloat(3.0f, 9.0f) * power;
		float up = ctx.RandomFloat(1.0f, 5.0f) * power;

		ParticleEmitParam p;
		float size = r * ctx.RandomFloat(0.5f, 1.0f);
		p.transform = { Vector3{ size, size, size }, {}, pos };
		p.velocity = Vector3{ std::cos(angle) * speed, up, std::sin(angle) * speed } * kFrameTime;
		p.acceleration = { 0.0f, -kGravity * kFrameTime * kFrameTime, 0.0f };
		p.drag = 0.9f;
		p.color = MixWhite(color, ctx.RandomFloat(0.2f, 0.6f));
		p.lifeTime = ctx.RandomInt(12, kSplashMaxLifeTime - 2);
		p.endScale = 0.1f;
		particles_->Emit(p);
	}

	// 当たった瞬間の光
	ParticleEmitParam flash;
	float flashSize = r * 5.0f * (std::max)(power, 0.5f);
	flash.transform = { Vector3{ flashSize, flashSize, flashSize }, {}, pos };
	flash.color = MixWhite(color, 0.5f);
	flash.lifeTime = 6;
	flash.endScale = 1.6f;
	particles_->Emit(flash);
}

void Bullet::EmitMuzzleFlash() {
	// 撃った位置で一瞬光る(弾の色を白に寄せる)
	Vector3 pos = { collider_.center.x, DrawHeight(), collider_.center.y };
	float size = (std::max)(data_.radius * 6.0f, 1.2f);
	ParticleEmitParam p;
	p.transform = { Vector3{ size, size, size }, {}, pos };
	Vector4 c = data_.color;
	p.color = { c.x + (1.0f - c.x) * 0.6f, c.y + (1.0f - c.y) * 0.6f, c.z + (1.0f - c.z) * 0.6f, 0.6f };
	p.lifeTime = 4;
	p.endScale = 0.4f;
	particles_->Emit(p);
}

void Bullet::EmitVanish() {
	Vector3 pos = { collider_.center.x, DrawHeight(), collider_.center.y };
	float size = data_.radius * 3.0f;
	ParticleEmitParam p;
	p.transform = { Vector3{ size, size, size }, {}, pos };
	p.color = { data_.color.x, data_.color.y, data_.color.z, 0.6f };
	p.lifeTime = 8;
	p.endScale = 1.8f;
	particles_->Emit(p);
}

bool Bullet::CanHit(const Character* target) const {
	return std::none_of(hitRecords_.begin(), hitRecords_.end(),
		[target](const HitRecord& r) { return r.target == target; });
}

void Bullet::RecordHit(const Character* target) {
	// ブーメランは、行き・帰りのそれぞれで同じ敵に1回だけ当たる(戻り始めるときに記録を消す)。光線は1回だけ
	if (PassesThrough()) {
		if (CanHit(target)) {
			hitRecords_.push_back({ target, std::numeric_limits<float>::infinity() });
		}
		return;
	}

	// 貫通弾の場合記録する
	if (!data_.traits.onHitEnemy.piercing) { return; }

	const float interval = data_.traits.onHitEnemy.piercing->hitInterval;
	if (interval <= 0.0f) { return; } // 0なら毎フレーム当たれる

	for (HitRecord& r : hitRecords_) {
		if (r.target == target) {
			r.remaining = interval;
			return;
		}
	}
	hitRecords_.push_back({ target, interval });
}

void Bullet::Update(MapCheck* mapCheck, EffectManager* effectManager, DamageAreaManager* damageAreaManager,
	const Vector2& playerPosition, const std::vector<BulletTarget>& enemies, std::vector<std::unique_ptr<Bullet>>& splitBullets) {
	auto& ctx = GameContext::GetInstance();

	// 同じ敵に当たれない時間を進める
	if (!hitRecords_.empty()) {
		const float dt = ctx.GetDeltatime();
		for (HitRecord& r : hitRecords_) { r.remaining -= dt; }
		std::erase_if(hitRecords_, [](const HitRecord& r) { return r.remaining <= 0.0f; });
	}

	if (!isDead_ && !UpdateChanges(playerPosition, splitBullets)) {
		UpdateHoming(mapCheck, playerPosition, enemies);
		Move(mapCheck, effectManager, damageAreaManager);

		lifeTime_--;
		if (lifeTime_ <= 0 && !isDead_) {
			isDead_ = true;
			if (!IsBeam()) { EmitVanish(); }
		}
	}
}

bool Bullet::UpdateChanges(const Vector2& playerPosition, std::vector<std::unique_ptr<Bullet>>& splitBullets) {
	// 狙う相手(プレイヤーの弾は、向きを変えない)
	std::optional<Vector2> target;
	if (team_ == Team::Enemy) { target = playerPosition; }

	const SplitChange* split = changeRunner_.Update(GameContext::GetInstance().GetDeltatime(), collider_.center, target, velocity_);
	if (!split) { return false; }
	Split(*split, splitBullets);
	return true;
}

void Bullet::Split(const SplitChange& split, std::vector<std::unique_ptr<Bullet>>& splitBullets) {
	const Vector2& front = changeRunner_.GetDirection();
	const float frontAngle = std::atan2(front.y, front.x);
	for (int i = 0; i < split.count; ++i) {
		const float angle = frontAngle + split.GetAngle(i) * std::numbers::pi_v<float> / 180.0f;

		std::unique_ptr<Bullet> bullet(new Bullet(*this)); // コピーは private なので make_unique は使えない
		BulletData& data = bullet->data_;
		data.speed = split.speed;
		data.radius *= split.radiusRate;
		data.damage *= split.damageRate;
		if (data.traits.onHitAnything.explode) { data.traits.onHitAnything.explode->damage *= split.damageRate; }
		bullet->collider_.radius = data.radius;
		bullet->velocity_ = Vector2{ std::cos(angle), std::sin(angle) } * split.speed;
		splitBullets.push_back(std::move(bullet));
	}

	isDead_ = true;
	EmitVanish();
}

void Bullet::UpdateHoming(const MapCheck* mapCheck, const Vector2& playerPosition, const std::vector<BulletTarget>& enemies) {
	if (!data_.traits.move.homing || !mapCheck || Length(velocity_) <= 0.0001f) { return; }
	const Homing& homing = *data_.traits.move.homing;

	// いちばん近い相手(壁の向こうの相手と、貫通した直後の相手は狙わない)
	std::optional<Vector2> target;
	float nearest = homing.range;
	auto check = [&](const Vector2& position) {
		const float distance = Length(position - collider_.center);
		if (distance > nearest || mapCheck->LineHitWall(collider_.center, position) <= 1.0f) { return; }
		nearest = distance;
		target = position;
		};
	if (team_ == Team::Enemy) {
		check(playerPosition);
	} else {
		for (const BulletTarget& enemy : enemies) {
			if (CanHit(enemy.character)) { check(enemy.position); }
		}
	}
	if (!target) { return; }

	// 1フレームに曲がれる角度まで、相手の方へ曲げる
	const Vector2 toTarget = *target - collider_.center;
	const float cross = velocity_.x * toTarget.y - velocity_.y * toTarget.x;
	const float dot = velocity_.x * toTarget.x + velocity_.y * toTarget.y;
	const float maxTurn = homing.turnSpeed * std::numbers::pi_v<float> / 180.0f * GameContext::GetInstance().GetDeltatime();
	const float turn = std::clamp(std::atan2(cross, dot), -maxTurn, maxTurn);
	const float c = std::cos(turn);
	const float s = std::sin(turn);
	velocity_ = { velocity_.x * c - velocity_.y * s, velocity_.x * s + velocity_.y * c };
}

void Bullet::UpdateBeam(const MapCheck* mapCheck) {
	Vector2 start = launchPos_;
	// 敵は倒されて先に消えることがあるので、撃った位置のままにする
	if (team_ == Team::Player && user_) { start += ToXZ(user_->GetTransform().translate) - launchUserPos_; }

	const Vector2 direction = Length(velocity_) > 0.0001f ? Normalize(velocity_) : Vector2{ 1.0f, 0.0f };
	const Vector2 line = direction * data_.traits.move.beam->length;
	const float hitRate = mapCheck ? mapCheck->LineHitWall(start, start + line) : 1.0f;

	// 当たり判定は、前の位置から今の位置までの線分で取る
	prePos_ = start;
	collider_.center = start + line * (std::min)(hitRate, 1.0f);
}

Vector2 Bullet::GetHitPosition(const Vector2& targetCenter) const {
	if (!IsBeam()) { return collider_.center; }
	const Vector2 line = collider_.center - prePos_;
	const float lengthSq = line.x * line.x + line.y * line.y;
	if (lengthSq <= 0.0001f) { return collider_.center; }
	const Vector2 toTarget = targetCenter - prePos_;
	return prePos_ + line * std::clamp((toTarget.x * line.x + toTarget.y * line.y) / lengthSq, 0.0f, 1.0f);
}

void Bullet::Erase() {
	if (isDead_) { return; }
	isDead_ = true;
	EmitSplash(kSplashCount / 2, 0.7f);
}

void Bullet::Hit() {
	// 光線は、突き抜けて消えない(飛び散りは、当たった場所のヒットエフェクトで足りる)
	if (isDead_ || IsBeam()) { return; }

	bool pierced = false;
	if (data_.traits.move.boomerang) {
		// ブーメランは敵を突き抜ける(行きと帰りで1回ずつ当たる)
		pierced = true;
	} else if (data_.traits.onHitEnemy.piercing) {
		int& current = data_.traits.onHitEnemy.piercing->current;
		int& maxCount = data_.traits.onHitEnemy.piercing->count;

		if (current < maxCount) {
			// 貫通(消さない)
			current++;
			pierced = true;
		} else {
			isDead_ = true;
		}
	} else {
		isDead_ = true;
	}

	// 飛び散り(貫通したときは控えめに)
	if (pierced) {
		EmitSplash(kSplashCount / 2, 0.7f);
	} else {
		EmitSplash(kSplashCount, 1.0f);
	}
}

void Bullet::Move(MapCheck* mapCheck, EffectManager* effectManager, DamageAreaManager* damageAreaManager) {
	auto& ctx = GameContext::GetInstance();
	prePos_ = collider_.center;

	// 光線
	if (IsBeam()) {
		UpdateBeam(mapCheck);
		return;
	}

	// 軌道回転
	if (data_.traits.move.orbit) {
		float angle = data_.traits.move.orbit->angle;
		float speed = data_.traits.move.orbit->speed;
		float radius = data_.traits.move.orbit->radius;
		collider_.center = ToXZ(user_->GetTransform().translate) + radius * Vector2(std::sin(angle), std::cos(angle));
		data_.traits.move.orbit->angle += speed * ctx.GetDeltatime();

		return;
	}

	// ブーメラン
	if (data_.traits.move.boomerang) {
		MoveBoomerang(mapCheck);
		return;
	}

	// 波
	if (data_.traits.move.wave) {
		Vector2 currentVel = velocity_;
		float amplitude = data_.traits.move.wave->amplitude;
		float speed = data_.traits.move.wave->speed;
		float maxAngle = data_.traits.move.wave->maxAngle * std::numbers::pi_v<float> / 180.0f;
		float sinWave_ = sinf(speed * std::numbers::pi_v<float> * data_.traits.move.wave->time) * amplitude;
		float angle = std::sin(data_.traits.move.wave->time * data_.traits.move.wave->speed * 2.0f * std::numbers::pi_v<float>) * maxAngle;
		currentVel = ToXZ(TransformVector(Vector3(velocity_.x, 0, velocity_.y), MakeRotateYMatrix(angle)));
		collider_.center += currentVel * ctx.GetDeltatime();
		data_.traits.move.wave->time += ctx.GetDeltatime();

		if (mapCheck->IsHitWall(collider_.center, collider_.radius)) {
			OnHitWall(effectManager, damageAreaManager);
		}
		return;
	}

	// 加速
	if (data_.traits.move.accel) {
		velocity_ *= data_.traits.move.accel->rate;
	}

	// 反射する場合、XとZ軸を片方ずつ動かす
	if (data_.traits.onHitWall.ricochet && data_.traits.onHitWall.ricochet->current < data_.traits.onHitWall.ricochet->count) {
		collider_.center.x += velocity_.x * ctx.GetDeltatime();
		// 反射
		if (mapCheck->IsHitWall(collider_.center, collider_.radius)) {
			data_.traits.onHitWall.ricochet->current++;
			velocity_.x *= -1;
			collider_.center.x += velocity_.x * 2 * ctx.GetDeltatime();
		}

		collider_.center.y += velocity_.y * ctx.GetDeltatime();
		// 反射
		if (mapCheck->IsHitWall(collider_.center, collider_.radius)) {
			data_.traits.onHitWall.ricochet->current++;
			velocity_.y *= -1;
			collider_.center.y += velocity_.y * 2 * ctx.GetDeltatime();
		}
	} else {
		collider_.center += velocity_ * ctx.GetDeltatime();
		if (mapCheck->IsHitWall(collider_.center, collider_.radius)) {
			if (data_.traits.around.pull) {
				// 引き寄せる弾は、壁の手前で止まって残る
				collider_.center = prePos_;
				velocity_ = {};
			} else {
				OnHitWall(effectManager, damageAreaManager);
			}
		}

	}
}

void Bullet::MoveBoomerang(MapCheck* mapCheck) {
	auto& ctx = GameContext::GetInstance();
	const float dt = ctx.GetDeltatime();
	Boomerang& boomerang = *data_.traits.move.boomerang;

	// 一定の割合で遅くなり、ちょうど distance 進んだところで止まる(v0^2 = 2 * a * distance)
	const float distance = (std::max)(boomerang.distance, 0.0001f);
	const float decel = data_.speed * data_.speed / (2.0f * distance);

	if (!boomerang.returning) {
		// ---- 行き ----
		boomerang.speed -= decel * dt;
		const Vector2 dir = Length(velocity_) > 0.0001f ? Normalize(velocity_) : Vector2{ 1.0f, 0.0f };
		if (boomerang.speed > 0.0f) {
			collider_.center += dir * boomerang.speed * dt;
			velocity_ = dir * boomerang.speed;
		}

		// 止まった、または壁に当たったら戻り始める(壁の中には入らない)
		const bool hitWall = mapCheck && mapCheck->IsHitWall(collider_.center, collider_.radius);
		if (hitWall) {
			collider_.center = prePos_;
		}
		if (boomerang.speed <= 0.0f || hitWall) {
			boomerang.returning = true;
			boomerang.speed = 0.0f;
			// 帰りでも同じ敵に当たれるようにする
			hitRecords_.clear();
		}
		return;
	}

	// ---- 帰り(壁はすり抜ける。引っかかって戻れなくならないように) ----
	boomerang.speed = (std::min)(boomerang.speed + decel * dt, boomerang.returnSpeed);
	const Vector2 toTarget = BoomerangReturnTarget() - collider_.center;
	const float remain = Length(toTarget);
	const float step = boomerang.speed * dt;

	// 戻ってきたら消える
	if (remain <= step + collider_.radius + kBoomerangCatchRange) {
		isDead_ = true;
		EmitVanish();
		return;
	}
	const Vector2 dir = toTarget / remain;
	collider_.center += dir * step;
	velocity_ = dir * boomerang.speed;
}

Vector2 Bullet::BoomerangReturnTarget() const {
	// プレイヤーは消えないので今の位置へ。敵は倒されて先に消えることがあるので、撃った位置へ戻る
	if (team_ == Team::Player && user_) {
		return ToXZ(user_->GetTransform().translate);
	}
	return launchPos_;
}

void Bullet::OnHitWall(EffectManager* effectManager, DamageAreaManager* damageAreaManager) {
	Hit();

	// 貫通弾は壁で消える
	if (data_.traits.onHitEnemy.piercing) {
		isDead_ = true;
	}

	OnHitAnything(effectManager, damageAreaManager);
}

void Bullet::OnHitAnything(EffectManager* effectManager, DamageAreaManager* damageAreaManager) {
	if (data_.traits.onHitAnything.explode && !IsBeam()) {
		effectManager->SpawnExplodeEffect({ collider_.center.x, 0.5f, collider_.center.y }, data_.traits.onHitAnything.explode->radius);

		DamageAreaParam param;
		param.damage = data_.traits.onHitAnything.explode->damage;
		param.circle = { data_.traits.onHitAnything.explode->radius, collider_.center };
		param.source = data_.source + "(爆発)";
		// 爆発にも弾の状態異常の蓄積を乗せる
		param.statusStack = data_.traits.onHitEnemy.GetStatusStack();
		param.owner = data_.owner;
		param.isFromPassive = data_.isFromPassive;
		damageAreaManager->AddArea(param, team_);
	}
}
