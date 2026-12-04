 #include "EffectManager.h"
#include <numbers>
#include <algorithm>
#include <cmath>

namespace {
	// 1フレームあたりの時間(パーティクルはフレーム単位で動く)
	constexpr float kFrameTime = 1.0f / 60.0f;

	// 終わったエフェクトを active から pool へ移す(解放せずに再利用する)
	template <class T, class Pred>
	void RecycleFinished(std::vector<std::unique_ptr<T>>& active, std::vector<std::unique_ptr<T>>& pool, Pred isFinished) {
		auto mid = std::stable_partition(active.begin(), active.end(),
			[&](const std::unique_ptr<T>& e) { return !isFinished(e); });
		for (auto it = mid; it != active.end(); ++it) {
			pool.push_back(std::move(*it));
		}
		active.erase(mid, active.end());
	}

	// pool から1つ取り出す(空なら nullptr)
	template <class T>
	std::unique_ptr<T> TakeFromPool(std::vector<std::unique_ptr<T>>& pool) {
		if (pool.empty()) { return nullptr; }
		std::unique_ptr<T> e = std::move(pool.back());
		pool.pop_back();
		return e;
	}

	Vector4 MixWhite(const Vector4& color, float t) {
		return {
			color.x + (1.0f - color.x) * t,
			color.y + (1.0f - color.y) * t,
			color.z + (1.0f - color.z) * t,
			color.w
		};
	}
}

void EffectManager::Initialize() {
	// 漂う光の粒
	ambient_ = std::make_unique<AmbientParticles>();
	// 前のシーンのヒットストップを持ち越さない
	HitStop::Clear();

	// 被弾・爆発の瞬間にモデルを作らないよう、先に用意しておく
	for (int i = 0; i < kHitPrewarmCount; ++i) {
		hitEffectPool_.push_back(CreateHitEffectModel());
		auto spark = std::make_unique<HitEffect>();
		spark->Initialize({}, { 1,1,1,1 }); // モデルの読み込み(再生はしない: プールにいる間は更新されない)
		hitSparkPool_.push_back(std::move(spark));
	}
	for (int i = 0; i < kExplodePrewarmCount; ++i) {
		explodePool_.push_back(std::make_unique<ExplodeEffect>());
	}
}

std::unique_ptr<Model> EffectManager::CreateHitEffectModel() {
	auto& asset = GameContext::GetInstance().Asset();
	auto effect = asset.LoadModel("Resources/Models/HitEffect", "hitEffect.obj");
	if (!hasHitEffectBaseMaterial_) {
		hitEffectBaseMaterial_ = effect->GetMaterial(0)->GetData();
		hasHitEffectBaseMaterial_ = true;
	}
	return effect;
}

void EffectManager::Update() {
	for (auto& effect : hitEffect_) {
		// 拡大
		effect->SetScale(effect->GetTransform().scale + Vector3{ hitEffectUpScaleSpeed_, hitEffectUpScaleSpeed_, hitEffectUpScaleSpeed_});
		
		// 薄くする
		MaterialData data = effect->GetMaterial(0)->GetData();
		data.color.w -= 0.1f;
		effect->GetMaterial(0)->SetData(data);
	}
	for (const auto& spark : hitSpark_) {
		spark->Update();
	}
	for (const auto& explode : explode_) {
		explode->Update();
	}
	for (const auto& death : death_) {
		death->Update();
	}
	std::erase_if(death_, [](const std::unique_ptr<DeathEffect>& effect) { return effect->IsFinished(); });
	for (const auto& burst : bursts_) {
		burst->Update();
	}
	std::erase_if(bursts_, [](const std::unique_ptr<ParticleBurst>& effect) { return effect->IsFinished(); });
	for (const auto& appear : appear_) {
		appear->Update();
	}
	std::erase_if(appear_, [](const std::unique_ptr<AppearEffect>& effect) { return effect->IsFinished(); });
	if (ambient_) {
		ambient_->Update(ambientCenter_);
	}

	// 消滅したエフェクトは削除せずプールに戻す(次の生成で再利用)
	RecycleFinished(hitEffect_, hitEffectPool_,
		[](const std::unique_ptr<Model>& effect) { return effect->GetMaterial(0)->GetData().color.w <= 0.0f; });
	RecycleFinished(hitSpark_, hitSparkPool_,
		[](const std::unique_ptr<HitEffect>& effect) { return effect->IsFinished(); });
	RecycleFinished(explode_, explodePool_,
		[](const std::unique_ptr<ExplodeEffect>& effect) { return effect->IsFinished(); });
}

void EffectManager::Draw(Camera* camera) {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	for (const auto& effect : hitEffect_) {
		Vector3 rotate = camera->transform_.rotate;
		rotate.x += std::numbers::pi_v<float>;
		effect->SetRotate(rotate);
		render.DrawModel(effect.get(), BlendMode::Add);
	}

	for (const auto& spark : hitSpark_) {
		spark->Draw(camera);
	}
	for (const auto& explode : explode_) {
		explode->Draw(camera);
	}
	for (const auto& death : death_) {
		death->Draw();
	}
	for (const auto& burst : bursts_) {
		burst->Draw();
	}
	for (const auto& appear : appear_) {
		appear->Draw();
	}
	if (ambient_) {
		ambient_->Draw();
	}
}

void EffectManager::SpawnAppearEffect(const Vector3& pos, float radius, float duration) {
	float size = std::clamp(radius / 0.5f, 0.6f, 3.0f);
	appear_.push_back(std::make_unique<AppearEffect>(Vector3{ pos.x, 0.0f, pos.z }, size, duration, kAppearColor));
}

void EffectManager::SpawnExplodeBurst(const Vector3& pos, float scale) {
	auto& ctx = GameContext::GetInstance();
	const float pi2 = std::numbers::pi_v<float> * 2.0f;
	auto burst = std::make_unique<ParticleBurst>(96, 64);

	// 光
	{
		ParticleEmitParam p;
		const float s = 7.0f * scale;
		p.transform = { Vector3{ s, s, s }, {}, pos };
		p.color = MixWhite(kExplodeColor, 0.6f);
		p.lifeTime = 7;
		p.endScale = 1.5f;
		burst->Emit(p);
	}
	// 地面を走る衝撃の輪
	const int ringCount = 28;
	for (int i = 0; i < ringCount; ++i) {
		float angle = pi2 * float(i) / float(ringCount);
		ParticleEmitParam p;
		p.transform = { Vector3{ 0.8f, 0.8f, 0.8f }, {}, Vector3{ pos.x, 0.3f, pos.z } };
		p.velocity = Vector3{ std::cos(angle) * 16.0f, 0.0f, std::sin(angle) * 16.0f } * (kFrameTime * scale);
		p.drag = 0.86f;
		p.color = MixWhite(kExplodeColor, 0.4f);
		p.lifeTime = 18;
		p.endScale = 0.3f;
		burst->Emit(p);
	}
	// 火花(上に飛んで落ちる)
	for (int i = 0; i < 26; ++i) {
		float angle = ctx.RandomFloat(0.0f, pi2);
		float speed = ctx.RandomFloat(5.0f, 13.0f) * scale;
		ParticleEmitParam p;
		float s = ctx.RandomFloat(0.2f, 0.45f);
		p.transform = { Vector3{ s, s, s }, {}, pos };
		p.velocity = Vector3{ std::cos(angle) * speed, ctx.RandomFloat(3.0f, 9.0f), std::sin(angle) * speed } * kFrameTime;
		p.acceleration = { 0.0f, -16.0f * kFrameTime * kFrameTime, 0.0f };
		p.drag = 0.92f;
		p.color = MixWhite(kExplodeColor, ctx.RandomFloat(0.0f, 0.6f));
		p.lifeTime = ctx.RandomInt(20, 40);
		p.endScale = 0.0f;
		burst->Emit(p);
	}
	// 残り火(ゆっくり昇る)
	for (int i = 0; i < 10; ++i) {
		float angle = ctx.RandomFloat(0.0f, pi2);
		float dist = ctx.RandomFloat(0.0f, 1.5f) * scale;
		ParticleEmitParam p;
		float s = ctx.RandomFloat(0.12f, 0.25f);
		p.transform = { Vector3{ s, s, s }, {}, pos + Vector3{ std::cos(angle) * dist, 0.0f, std::sin(angle) * dist } };
		p.velocity = Vector3{ 0.0f, ctx.RandomFloat(1.0f, 2.5f), 0.0f } * kFrameTime;
		p.color = kExplodeColor;
		p.lifeTime = ctx.RandomInt(40, 60);
		p.endScale = 0.0f;
		p.fadeIn = 8;
		burst->Emit(p);
	}
	bursts_.push_back(std::move(burst));
}

void EffectManager::SpawnPickupEffect(const Vector3& pos, const Vector4& color) {
	auto& ctx = GameContext::GetInstance();
	const float pi2 = std::numbers::pi_v<float> * 2.0f;
	auto burst = std::make_unique<ParticleBurst>(40, 40);
	Vector3 center = { pos.x, 0.6f, pos.z };

	// 光
	{
		ParticleEmitParam p;
		p.transform = { Vector3{ 1.6f, 1.6f, 1.6f }, {}, center };
		p.color = MixWhite(color, 0.5f);
		p.lifeTime = 8;
		p.endScale = 1.6f;
		burst->Emit(p);
	}
	// 横に広がる輪
	const int ringCount = 10;
	for (int i = 0; i < ringCount; ++i) {
		float angle = pi2 * float(i) / float(ringCount);
		ParticleEmitParam p;
		p.transform = { Vector3{ 0.25f, 0.25f, 0.25f }, {}, center };
		p.velocity = Vector3{ std::cos(angle) * 5.0f, 0.0f, std::sin(angle) * 5.0f } * kFrameTime;
		p.drag = 0.88f;
		p.color = MixWhite(color, 0.3f);
		p.lifeTime = 14;
		p.endScale = 0.0f;
		burst->Emit(p);
	}
	// 昇るきらめき
	for (int i = 0; i < 12; ++i) {
		float angle = ctx.RandomFloat(0.0f, pi2);
		float speed = ctx.RandomFloat(0.5f, 2.0f);
		ParticleEmitParam p;
		float s = ctx.RandomFloat(0.12f, 0.25f);
		p.transform = { Vector3{ s, s, s }, {}, center };
		p.velocity = Vector3{ std::cos(angle) * speed, ctx.RandomFloat(2.5f, 5.0f), std::sin(angle) * speed } * kFrameTime;
		p.drag = 0.95f;
		p.color = MixWhite(color, ctx.RandomFloat(0.2f, 0.7f));
		p.lifeTime = ctx.RandomInt(18, 36);
		p.endScale = 0.0f;
		burst->Emit(p);
	}
	bursts_.push_back(std::move(burst));
}

void EffectManager::SpawnBarrierEffect(const std::vector<Vector3>& positions, bool isAppear) {
	if (positions.empty()) { return; }
	auto& ctx = GameContext::GetInstance();
	const float pi2 = std::numbers::pi_v<float> * 2.0f;
	auto burst = std::make_unique<ParticleBurst>(int(positions.size()) * 4 + 8, 48);

	for (const Vector3& tile : positions) {
		Vector3 base = { tile.x, 0.1f, tile.z };
		if (isAppear) {
			// 床から光が昇って壁になる
			for (int i = 0; i < 2; ++i) {
				ParticleEmitParam p;
				float s = ctx.RandomFloat(0.3f, 0.5f);
				p.transform = { Vector3{ s, s, s }, {}, base + Vector3{ ctx.RandomFloat(-0.6f, 0.6f), 0.0f, ctx.RandomFloat(-0.6f, 0.6f) } };
				p.velocity = Vector3{ 0.0f, ctx.RandomFloat(3.0f, 5.0f), 0.0f } * kFrameTime;
				p.drag = 0.95f;
				p.color = MixWhite(kBarrierColor, 0.3f);
				p.lifeTime = ctx.RandomInt(18, 30);
				p.endScale = 0.0f;
				burst->Emit(p);
			}
		} else {
			// 光の粒になって散る
			ParticleEmitParam flash;
			flash.transform = { Vector3{ 1.8f, 1.8f, 1.8f }, {}, base + Vector3{ 0.0f, 0.7f, 0.0f } };
			flash.color = MixWhite(kBarrierColor, 0.4f);
			flash.lifeTime = 10;
			flash.endScale = 0.3f;
			burst->Emit(flash);

			for (int i = 0; i < 3; ++i) {
				float angle = ctx.RandomFloat(0.0f, pi2);
				float speed = ctx.RandomFloat(1.0f, 3.0f);
				ParticleEmitParam p;
				float s = ctx.RandomFloat(0.2f, 0.4f);
				p.transform = { Vector3{ s, s, s }, {}, base + Vector3{ 0.0f, ctx.RandomFloat(0.2f, 1.4f), 0.0f } };
				p.velocity = Vector3{ std::cos(angle) * speed, ctx.RandomFloat(1.5f, 4.0f), std::sin(angle) * speed } * kFrameTime;
				p.acceleration = { 0.0f, -4.0f * kFrameTime * kFrameTime, 0.0f };
				p.drag = 0.95f;
				p.color = MixWhite(kBarrierColor, ctx.RandomFloat(0.0f, 0.5f));
				p.lifeTime = ctx.RandomInt(24, 44);
				p.endScale = 0.0f;
				burst->Emit(p);
			}
		}
	}
	bursts_.push_back(std::move(burst));
}

void EffectManager::SpawnDeathEffect(const Vector3& pos, float radius) {
	// 半径0.5を基準の大きさにする
	float size = std::clamp(radius / 0.5f, 0.6f, 3.0f);
	death_.push_back(std::make_unique<DeathEffect>(pos, size, kDeathColor));
}

void EffectManager::SpawnHitEffect(const Vector3& pos) {
	// プールに残っていれば再利用し、なければ作る
	auto effect = TakeFromPool(hitEffectPool_);
	if (!effect) {
		effect = CreateHitEffectModel();
	}
	effect->SetTransform({ {0.5f,0.5f,0.5f},{},pos });
	effect->GetMaterial(0)->SetData(hitEffectBaseMaterial_); // 薄くなったアルファを戻す
	hitEffect_.push_back(std::move(effect));

	auto spark = TakeFromPool(hitSparkPool_);
	if (!spark) {
		spark = std::make_unique<HitEffect>();
	}
	spark->Initialize(pos, { 1,1,1,1 });
	hitSpark_.push_back(std::move(spark));
}

void EffectManager::SpawnExplodeEffect(const Vector3 pos, float radius) {
	// ドームのモデルは半径1なので、最大の大きさ = 爆発の半径
	auto explode = TakeFromPool(explodePool_);
	if (!explode) {
		explode = std::make_unique<ExplodeEffect>();
	}
	explode->Start(pos, Vector4{ 1,1,1,1 }, radius);
	explode_.push_back(std::move(explode));

	// 火花と衝撃の輪
	// 小さすぎる・大きすぎる爆発でも見えるように、演出の倍率は範囲を決めておく
	SpawnExplodeBurst(pos, std::clamp(radius / kExplodeBaseRadius, 0.4f, 2.0f));
}
