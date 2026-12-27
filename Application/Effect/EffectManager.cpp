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

	Vector4 LerpColor(const Vector4& a, const Vector4& b, float t) {
		return {
			a.x + (b.x - a.x) * t,
			a.y + (b.y - a.y) * t,
			a.z + (b.z - a.z) * t,
			a.w + (b.w - a.w) * t
		};
	}
}

void EffectManager::Initialize() {
	// 漂う光の粒
	ambient_ = std::make_unique<AmbientParticles>();
	// 前のシーンのヒットストップを持ち越さない
	HitStop::Clear();

	// 被弾の瞬間にモデルを作らないよう、先に用意しておく
	for (int i = 0; i < kHitPrewarmCount; ++i) {
		hitEffectPool_.push_back(CreateHitEffectModel());
		auto spark = std::make_unique<HitEffect>();
		spark->Initialize({}, { 1,1,1,1 }); // モデルの読み込み(再生はしない: プールにいる間は更新されない)
		hitSparkPool_.push_back(std::move(spark));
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

void EffectManager::SpawnExplodeBurst(const Vector3& pos, float radius, float scale) {
	auto& ctx = GameContext::GetInstance();
	const float pi2 = std::numbers::pi_v<float> * 2.0f;
	// 爆発の大きさで増やす粒の数の倍率
	const float countRate = std::clamp(scale, 0.75f, 1.5f);
	auto burst = std::make_unique<ParticleBurst>(288, 72);

	// ---- 閃光(白い芯 + 範囲いっぱいの橙の光) ----
	{
		ParticleEmitParam p;
		float s = 5.0f * scale;
		p.transform = { Vector3{ s, s, s }, {}, pos };
		p.color = MixWhite(kExplodeColor, 0.9f);
		p.lifeTime = 8;
		p.endScale = 2.2f;
		burst->Emit(p);

		// 光の大きさを爆発の直径に合わせて、届く範囲を一瞬見せる
		s = radius * 2.0f;
		p.transform = { Vector3{ s, s, s }, {}, pos };
		p.color = { kExplodeColor.x, kExplodeColor.y, kExplodeColor.z, 0.7f };
		p.lifeTime = 14;
		p.endScale = 1.3f;
		burst->Emit(p);
	}

	// ---- 熱い芯(中心で白黄色に膨らむ) ----
	for (int i = 0; i < 6; ++i) {
		ParticleEmitParam p;
		float s = ctx.RandomFloat(1.2f, 1.8f) * scale;
		p.transform = { Vector3{ s, s, s }, {}, pos + Vector3{ ctx.RandomFloat(-0.3f, 0.3f), ctx.RandomFloat(0.0f, 0.4f), ctx.RandomFloat(-0.3f, 0.3f) } * scale };
		Vector4 color = MixWhite(kExplodeColor, ctx.RandomFloat(0.5f, 0.8f));
		color.w = 0.8f;
		p.color = color;
		p.lifeTime = ctx.RandomInt(10, 16);
		p.endScale = 2.0f;
		burst->Emit(p);
	}

	// ---- 炎の塊(ぼやけた大きな粒が膨らみながら、黄から赤へ薄れる) ----
	const int fireCount = int(22 * countRate);
	for (int i = 0; i < fireCount; ++i) {
		float angle = ctx.RandomFloat(0.0f, pi2);
		// 中心から外へ。抵抗 drag で止まるまでに進む距離は 速さ / (1 - drag)
		const float drag = 0.84f;
		float travel = ctx.RandomFloat(0.3f, 0.8f) * radius;
		float speed = travel * (1.0f - drag);

		ParticleEmitParam p;
		float s = ctx.RandomFloat(1.4f, 2.4f) * scale;
		p.transform = { Vector3{ s, s, s }, {}, pos + Vector3{ 0.0f, ctx.RandomFloat(-0.2f, 0.4f) * scale, 0.0f } };
		p.velocity = Vector3{ std::cos(angle) * speed, ctx.RandomFloat(0.02f, 0.1f) * scale, std::sin(angle) * speed };
		p.acceleration = { 0.0f, 1.5f * kFrameTime * kFrameTime, 0.0f }; // 熱で少し昇る
		p.drag = drag;
		Vector4 color = LerpColor(MixWhite(kExplodeColor, 0.35f), kExplodeDeepColor, ctx.RandomFloat(0.0f, 1.0f));
		color.w = 0.75f;
		p.color = color;
		p.lifeTime = ctx.RandomInt(18, 32);
		p.endScale = 1.8f;
		burst->Emit(p);
	}

	// ---- 地面を走る衝撃の輪(2重。速い輪と遅い輪が、どちらもちょうど爆発の半径で止まる) ----
	{
		struct Ring {
			float drag;		// 小さいほど速く着いて止まる
			float size;
			float whiteRate;
			int lifeTime;
		};
		const Ring rings[] = {
			{ 0.80f, 0.95f, 0.65f, 18 },	// 先に走る明るい輪
			{ 0.90f, 0.8f, 0.3f, 32 },		// 追いかける橙の輪
		};
		const int ringCount = int(32 * countRate);
		for (const Ring& ring : rings) {
			const float speed = radius * (1.0f - ring.drag);
			for (int i = 0; i < ringCount; ++i) {
				float angle = pi2 * (float(i) + 0.5f * float(&ring - rings)) / float(ringCount);
				ParticleEmitParam p;
				float s = ring.size * std::clamp(scale, 0.6f, 1.4f);
				p.transform = { Vector3{ s, s, s }, {}, Vector3{ pos.x, 0.25f, pos.z } };
				p.velocity = Vector3{ std::cos(angle) * speed, 0.0f, std::sin(angle) * speed };
				p.drag = ring.drag;
				p.color = MixWhite(kExplodeColor, ring.whiteRate);
				p.lifeTime = ring.lifeTime;
				p.endScale = 0.35f;
				burst->Emit(p);
			}
		}
	}

	// ---- 火花(勢いよく上に飛んで落ちる) ----
	const int sparkCount = int(44 * countRate);
	for (int i = 0; i < sparkCount; ++i) {
		float angle = ctx.RandomFloat(0.0f, pi2);
		float speed = ctx.RandomFloat(6.0f, 16.0f) * scale;
		ParticleEmitParam p;
		float s = ctx.RandomFloat(0.2f, 0.45f);
		p.transform = { Vector3{ s, s, s }, {}, pos };
		p.velocity = Vector3{ std::cos(angle) * speed, ctx.RandomFloat(4.0f, 13.0f), std::sin(angle) * speed } * kFrameTime;
		p.acceleration = { 0.0f, -16.0f * kFrameTime * kFrameTime, 0.0f };
		p.drag = 0.93f;
		p.color = MixWhite(kExplodeColor, ctx.RandomFloat(0.3f, 0.9f));
		p.lifeTime = ctx.RandomInt(24, 46);
		p.endScale = 0.0f;
		burst->Emit(p);
	}

	// ---- 残り火(炎が消えたあとに、ゆっくり昇る) ----
	for (int i = 0; i < 20; ++i) {
		float angle = ctx.RandomFloat(0.0f, pi2);
		float dist = ctx.RandomFloat(0.0f, 0.7f) * radius;
		ParticleEmitParam p;
		float s = ctx.RandomFloat(0.18f, 0.36f);
		p.transform = { Vector3{ s, s, s }, {}, pos + Vector3{ std::cos(angle) * dist, ctx.RandomFloat(0.0f, 0.6f), std::sin(angle) * dist } };
		p.velocity = Vector3{ ctx.RandomFloat(-0.4f, 0.4f), ctx.RandomFloat(1.0f, 2.5f), ctx.RandomFloat(-0.4f, 0.4f) } * kFrameTime;
		p.drag = 0.99f;
		p.color = MixWhite(LerpColor(kExplodeColor, kExplodeDeepColor, ctx.RandomFloat(0.0f, 0.5f)), 0.2f);
		p.lifeTime = ctx.RandomInt(44, 66);
		p.endScale = 0.0f;
		p.fadeIn = 10;
		burst->Emit(p);
	}
	bursts_.push_back(std::move(burst));
}

void EffectManager::SpawnFreezeEffect(const Vector3& pos, float radius) {
	constexpr Vector4 kIceColor = { 0.35f, 0.75f, 1.0f, 1.0f };
	constexpr int kShardCount = 20;		// 飛び散る氷の粒の数
	constexpr int kFlashLifeTime = 10;	// 中心の光の長さ(フレーム)
	constexpr int kDuration = 40;		// 全体の長さ(フレーム)

	auto& ctx = GameContext::GetInstance();
	const float pi2 = std::numbers::pi_v<float> * 2.0f;
	auto burst = std::make_unique<ParticleBurst>(kShardCount + 1, kDuration);
	const Vector3 center = { pos.x, 0.6f, pos.z };

	// 光
	{
		ParticleEmitParam p;
		const float s = radius * 3.0f;
		p.transform = { Vector3{ s, s, s }, {}, center };
		p.color = MixWhite(kIceColor, 0.4f);
		p.lifeTime = kFlashLifeTime;
		p.endScale = 1.6f;
		burst->Emit(p);
	}
	// 体のまわりから飛び散る氷の粒
	for (int i = 0; i < kShardCount; ++i) {
		const float angle = pi2 * float(i) / float(kShardCount);
		const float speed = ctx.RandomFloat(2.0f, 4.5f);
		const float s = ctx.RandomFloat(0.15f, 0.3f);
		ParticleEmitParam p;
		p.transform = { Vector3{ s, s, s }, {}, center + Vector3{ std::cos(angle), 0.0f, std::sin(angle) } * radius };
		p.velocity = Vector3{ std::cos(angle) * speed, ctx.RandomFloat(0.5f, 2.5f), std::sin(angle) * speed } * kFrameTime;
		p.drag = 0.9f;
		p.color = MixWhite(kIceColor, ctx.RandomFloat(0.1f, 0.6f));
		p.lifeTime = ctx.RandomInt(20, kDuration);
		p.endScale = 0.0f;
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
	// 粒子だけで作る(閃光・炎の塊・衝撃の輪・火花・残り火)
	// 小さすぎる・大きすぎる爆発でも見えるように、粒の大きさの倍率は範囲を決めておく
	SpawnExplodeBurst(pos, radius, std::clamp(radius / kExplodeBaseRadius, 0.4f, 2.0f));
}

void EffectManager::SpawnLightningEffect(const std::vector<Vector3>& path, const Vector4& color) {
	auto& ctx = GameContext::GetInstance();
	constexpr float kHeight = 0.8f;			// 稲妻の高さ
	constexpr float kBendInterval = 0.7f;	// 折れ曲がる間隔
	constexpr float kBendWidth = 0.35f;		// 折れ曲がる幅
	constexpr float kGrainInterval = 0.12f;	// 粒の間隔
	constexpr float kGrainSize = 0.45f;
	constexpr int kLifeTime = 14;

	// 敵と敵の間を、ジグザグの点でつなぐ
	std::vector<Vector3> points;
	for (size_t i = 0; i < path.size(); ++i) {
		const Vector3 to = path[i] + Vector3{ 0.0f, kHeight, 0.0f };
		if (i > 0) {
			const Vector3 from = path[i - 1] + Vector3{ 0.0f, kHeight, 0.0f };
			const Vector3 diff = to - from;
			const float length = Length(diff);
			const Vector3 side = length > 0.0f ? Vector3{ -diff.z / length, 0.0f, diff.x / length } : Vector3{};
			const int bends = int(length / kBendInterval);
			for (int k = 1; k < bends; ++k) {
				points.push_back(from + diff * (float(k) / float(bends)) + side * ctx.RandomFloat(-kBendWidth, kBendWidth)
					+ Vector3{ 0.0f, ctx.RandomFloat(-kBendWidth, kBendWidth), 0.0f });
			}
		}
		points.push_back(to);
	}

	// 点の間に粒を並べる
	std::vector<ParticleEmitParam> grains;
	for (size_t i = 1; i < points.size(); ++i) {
		const Vector3 diff = points[i] - points[i - 1];
		const int count = (std::max)(int(std::ceil(Length(diff) / kGrainInterval)), 1);
		for (int k = 0; k < count; ++k) {
			ParticleEmitParam p;
			p.transform = { Vector3{ kGrainSize, kGrainSize, kGrainSize }, {}, points[i - 1] + diff * (float(k) / float(count)) };
			p.color = MixWhite(color, 0.5f);
			p.lifeTime = ctx.RandomInt(kLifeTime / 2, kLifeTime - 2);
			p.endScale = 0.2f;
			grains.push_back(p);
		}
	}
	if (grains.empty()) { return; }

	auto burst = std::make_unique<ParticleBurst>(int(grains.size()), kLifeTime);
	for (const ParticleEmitParam& grain : grains) { burst->Emit(grain); }
	bursts_.push_back(std::move(burst));
}
