#include "Data/WeaponSerializer.h"
#include "Data/DataFieldJson.h"
#include "Data/ItemTagJson.h"
#include "Objects/Bullet/BulletChangeRunner.h"
#include <algorithm>
#include <cmath>
#include <format>

namespace {

using json = nlohmann::json;
using ojson = nlohmann::ordered_json;

// 小数点以下での誤差を修正
ojson FixFloat(float v) { return JsonFloat(v); }

// キーが無い・型が違う場合は既定値を返す
template <typename T>
T Get(const json& j, const char* key, T defaultValue) {
	const auto it = j.find(key);
	if (it == j.end()) { return defaultValue; }
	try {
		return it->get<T>();
	} catch (...) {
		return defaultValue;
	}
}

// オブジェクトならそのポインタ
const json* Obj(const json& j, const char* key) {
	const auto it = j.find(key);
	return (it != j.end() && it->is_object()) ? &(*it) : nullptr;
}

// Fields を持つ性質1つ分の読み書き
template <class T>
void ReadTrait(const json& parent, const char* key, std::optional<T>& out) {
	const json* v = Obj(parent, key);
	if (!v) { return; }
	T value{};
	T::Fields(value, [v](const DataField& field, auto& x) { DataFieldJson::ReadField(*v, field, x); });
	out = value;
}
template <class T>
void WriteTrait(ojson& parent, const char* key, const std::optional<T>& trait) {
	if (!trait) { return; }
	ojson v = ojson::object();
	T::Fields(*trait, [&v](const DataField& field, const auto& x) { v[field.key] = DataFieldJson::WriteField(x); });
	parent[key] = std::move(v);
}

// 1フレームの時間(弾の寿命はフレーム数なので、秒に直すときに使う)
constexpr float kFrameTime = 1.0f / 60.0f;
// 分裂でこれより増えるなら警告する(1発あたり)
constexpr double kMaxSplitTotal = 100.0;
// 光線の寿命の最小(最後のフレームは消えた扱いで当たらないため、2フレームは要る)
constexpr int kMinBeamLifeTime = 2;

// [x, y, z] の配列(無い・形が違うときは既定値)
Vector3 GetVec3(const json& j, const char* key, const Vector3& defaultValue) {
	const auto it = j.find(key);
	if (it == j.end() || !it->is_array() || it->size() != 3) { return defaultValue; }
	try {
		return { (*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>() };
	} catch (...) {
		return defaultValue;
	}
}
ojson Vec3(const Vector3& v) { return ojson::array({ FixFloat(v.x), FixFloat(v.y), FixFloat(v.z) }); }

} // namespace

namespace WeaponSerializer {

BulletData BulletFromJson(const json& j) {
	BulletData b{};

	// 既定値
	b.damage = 1.0f;
	b.radius = 0.3f;
	b.speed = 10.0f;
	b.lifeTime = 60;
	b.knockback = 0.2f;
	b.color = { 1.0f, 1.0f, 1.0f, 1.0f };

	if (!j.is_object()) { return b; }

	b.damage = Get(j, "damage", b.damage);
	b.radius = Get(j, "radius", b.radius);
	b.speed = Get(j, "speed", b.speed);
	b.lifeTime = Get(j, "lifeTime", b.lifeTime);
	b.knockback = Get(j, "knockback", b.knockback);

	const auto color = j.find("color");
	if (color != j.end() && color->is_array() && color->size() >= 3) {
		try {
			b.color.x = (*color)[0].get<float>();
			b.color.y = (*color)[1].get<float>();
			b.color.z = (*color)[2].get<float>();
			b.color.w = color->size() >= 4 ? (*color)[3].get<float>() : 1.0f;
		} catch (...) {}
	}

	// 弾の性質
	if (const json* traits = Obj(j, "traits")) {
		auto& t = b.traits;

		if (const json* move = Obj(*traits, "move")) {
			if (const json* v = Obj(*move, "orbit")) {
				Orbit o{};
				o.radius = Get(*v, "radius", 3.0f);
				o.speed = Get(*v, "speed", 2.0f);
				t.move.orbit = o;
			}
			if (const json* v = Obj(*move, "wave")) {
				Wave o{};
				o.amplitude = Get(*v, "amplitude", 1.0f);
				o.speed = Get(*v, "speed", 1.0f);
				o.maxAngle = Get(*v, "maxAngle", 30.0f);
				t.move.wave = o;
			}
			if (const json* v = Obj(*move, "accel")) {
				Accel o{};
				o.rate = Get(*v, "rate", 1.02f);
				t.move.accel = o;
			}
			if (const json* v = Obj(*move, "boomerang")) {
				Boomerang o{};
				o.distance = Get(*v, "distance", 8.0f);
				o.returnSpeed = Get(*v, "returnSpeed", 15.0f);
				t.move.boomerang = o;
			}
			ReadTrait(*move, "homing", t.move.homing);
			ReadTrait(*move, "beam", t.move.beam);
		}

		if (const json* around = Obj(*traits, "around")) {
			ReadTrait(*around, "pull", t.around.pull);
			ReadTrait(*around, "eraseBullet", t.around.eraseBullet);
		}

		if (const json* any = Obj(*traits, "onHitAnything")) {
			if (const json* v = Obj(*any, "explode")) {
				Explode o{};
				o.radius = Get(*v, "radius", 3.0f);
				// 未指定なら弾のダメージをそのまま使う
				o.damage = Get(*v, "damage", b.damage);
				t.onHitAnything.explode = o;
			}
		}

		if (const json* wall = Obj(*traits, "onHitWall")) {
			if (const json* v = Obj(*wall, "ricochet")) {
				Ricochet o{};
				o.count = Get(*v, "count", 1);
				o.onHitEnemy = Get(*v, "onHitEnemy", false);
				o.toEnemy = Get(*v, "toEnemy", false);
				t.onHitWall.ricochet = o;
			}
		}

		if (const json* enemy = Obj(*traits, "onHitEnemy")) {
			if (const json* v = Obj(*enemy, "piercing")) {
				Piercing o{};
				o.count = Get(*v, "count", 1);
				o.hitInterval = Get(*v, "hitInterval", o.hitInterval);
				t.onHitEnemy.piercing = o;
			}
			if (const json* v = Obj(*enemy, "slow")) {
				Slow o{};
				o.rate = Get(*v, "rate", 50.0f);
				o.time = Get(*v, "time", 2.0f);
				t.onHitEnemy.slow = o;
			}
			if (const json* v = Obj(*enemy, "burn")) {
				Burn o{};
				o.stack = Get(*v, "stack", 20.0f);
				t.onHitEnemy.burn = o;
			}
			if (const json* v = Obj(*enemy, "freeze")) {
				Freeze o{};
				o.stack = Get(*v, "stack", 1.0f);
				t.onHitEnemy.freeze = o;
			}
			ReadTrait(*enemy, "volt", t.onHitEnemy.volt);
		}
	}

	// 途中変化(知らない種類は読み飛ばす)
	const auto changes = j.find("changes");
	if (changes != j.end() && changes->is_array()) {
		for (const json& c : *changes) {
			BulletChange change;
			if (!c.is_object() || !DataFieldJson::Read(c, change.action)) { continue; }
			change.time = (std::max)(Get(c, "time", change.time), 0.0f);
			b.changes.push_back(change);
		}
	}
	return b;
}

WeaponData FromJson(const std::string& name, const json& j) {
	WeaponData w{};
	w.name = name;

	// 既定値
	w.rarity = Rarity::Common;
	w.stats = { 0.5f, 0.5f, 1.0f, 1.0f };
	w.bullet = BulletFromJson(json::object());

	if (!j.is_object()) { return w; }

	w.displayName = Get<std::string>(j, "displayName", "");
	w.modelName = Get<std::string>(j, "modelName", "");
	// モデルの補正(書かれていなければ補正なし)
	if (const json* m = Obj(j, "modelOffset")) {
		auto& o = w.modelOffset;
		o.scale = Get(*m, "scale", o.scale);
		o.rotate = GetVec3(*m, "rotate", o.rotate);
		o.translate = GetVec3(*m, "translate", o.translate);
		o.color = GetVec3(*m, "color", o.color);
		if (m->contains("muzzle")) {
			o.useMuzzle = true;
			o.muzzle = GetVec3(*m, "muzzle", o.muzzle);
		}
	}
	w.description = Get<std::string>(j, "description", "");
	w.rarity = Get<Rarity>(j, "rarity", Rarity::Common);
	w.tags = ItemTagJson::Read(j);

	w.stats.weight = Get(j, "weight", w.stats.weight);
	w.stats.shootCoolTime = Get(j, "shootCoolTime", w.stats.shootCoolTime);
	w.stats.maxCharge = Get(j, "maxCharge", w.stats.maxCharge);
	w.stats.chargeTime = Get(j, "chargeTime", w.stats.chargeTime);
	w.stats.spread = Get(j, "spread", w.stats.spread);

	// 弾
	if (const json* bullet = Obj(j, "bullet")) { w.bullet = BulletFromJson(*bullet); }

	// 武器の性質
	if (const json* traits = Obj(j, "traits")) {
		if (const json* v = Obj(*traits, "multiShot")) {
			MultiShotParam o{};
			o.count = static_cast<int8_t>(std::clamp(Get(*v, "count", 3), 1, 127));
			o.maxAngle = Get(*v, "maxAngle", 30.0f);
			o.random = Get(*v, "random", false);
			w.traits.multiShot = o;
		}
		if (const json* v = Obj(*traits, "charge")) {
			ChargeParam o{};
			o.time = Get(*v, "time", 1.0f);
			o.damage = Get(*v, "damage", 5.0f);
			w.traits.charge = o;
		}
		if (const json* v = Obj(*traits, "burst")) {
			BurstParam o{};
			o.count = Get(*v, "count", 3);
			o.interval = Get(*v, "interval", 0.1f);
			w.traits.burst = o;
		}
		if (const json* v = Obj(*traits, "rampUp")) {
			RampUpParam o{};
			o.stepRate = Get(*v, "stepRate", 0.9f);
			o.minRate = Get(*v, "minRate", 0.25f);
			o.resetTime = Get(*v, "resetTime", 0.4f);
			w.traits.rampUp = o;
		}
		if (const json* v = Obj(*traits, "areaAttack")) {
			AreaAttackParam o{};
			o.radius = Get(*v, "radius", 2.0f);
			o.delay = Get(*v, "delay", 0.8f);
			o.duration = Get(*v, "duration", 0.0f);
			o.hitInterval = Get(*v, "hitInterval", 0.5f);
			o.offset = Get(*v, "offset", 3.0f);
			if (const json* lob = Obj(*v, "lob")) {
				AreaLobParam l{};
				l.height = Get(*lob, "height", 3.0f);
				o.lob = l;
			}
			w.traits.areaAttack = o;
		}
	}

	return w;
}

ojson BulletToJson(const BulletData& b) {
	ojson bullet = ojson::object();
	bullet["damage"] = FixFloat(b.damage);
	bullet["radius"] = FixFloat(b.radius);
	bullet["speed"] = FixFloat(b.speed);
	bullet["lifeTime"] = b.lifeTime;
	bullet["knockback"] = FixFloat(b.knockback);
	bullet["color"] = ojson::array({ FixFloat(b.color.x), FixFloat(b.color.y), FixFloat(b.color.z), FixFloat(b.color.w) });

	// 弾の性質
	const auto& t = b.traits;
	ojson traits = ojson::object();

	ojson move = ojson::object();
	if (t.move.orbit) {
		move["orbit"] = { { "radius", FixFloat(t.move.orbit->radius) }, { "speed", FixFloat(t.move.orbit->speed) } };
	}
	if (t.move.wave) {
		move["wave"] = { { "amplitude", FixFloat(t.move.wave->amplitude) }, { "speed", FixFloat(t.move.wave->speed) }, { "maxAngle", FixFloat(t.move.wave->maxAngle) } };
	}
	if (t.move.accel) {
		move["accel"] = { { "rate", FixFloat(t.move.accel->rate) } };
	}
	if (t.move.boomerang) {
		move["boomerang"] = { { "distance", FixFloat(t.move.boomerang->distance) }, { "returnSpeed", FixFloat(t.move.boomerang->returnSpeed) } };
	}
	WriteTrait(move, "homing", t.move.homing);
	WriteTrait(move, "beam", t.move.beam);
	if (!move.empty()) { traits["move"] = move; }

	ojson around = ojson::object();
	WriteTrait(around, "pull", t.around.pull);
	WriteTrait(around, "eraseBullet", t.around.eraseBullet);
	if (!around.empty()) { traits["around"] = around; }

	if (t.onHitAnything.explode) {
		traits["onHitAnything"] = { { "explode", { { "damage", FixFloat(t.onHitAnything.explode->damage) }, { "radius", FixFloat(t.onHitAnything.explode->radius) } } } };
	}

	if (t.onHitWall.ricochet) {
		const auto& r = *t.onHitWall.ricochet;
		traits["onHitWall"] = { { "ricochet", { { "count", r.count }, { "onHitEnemy", r.onHitEnemy }, { "toEnemy", r.toEnemy } } } };
	}

	ojson onHitEnemy = ojson::object();
	if (t.onHitEnemy.piercing) {
		onHitEnemy["piercing"] = { { "count", t.onHitEnemy.piercing->count }, { "hitInterval", FixFloat(t.onHitEnemy.piercing->hitInterval) } };
	}
	if (t.onHitEnemy.slow) {
		onHitEnemy["slow"] = { { "rate", FixFloat(t.onHitEnemy.slow->rate) }, { "time", FixFloat(t.onHitEnemy.slow->time) } };
	}
	if (t.onHitEnemy.burn) {
		onHitEnemy["burn"] = { { "stack", FixFloat(t.onHitEnemy.burn->stack) } };
	}
	if (t.onHitEnemy.freeze) {
		onHitEnemy["freeze"] = { { "stack", FixFloat(t.onHitEnemy.freeze->stack) } };
	}
	WriteTrait(onHitEnemy, "volt", t.onHitEnemy.volt);
	if (!onHitEnemy.empty()) { traits["onHitEnemy"] = onHitEnemy; }

	if (!traits.empty()) { bullet["traits"] = traits; }

	// 途中変化
	for (const BulletChange& change : b.changes) {
		ojson c = ojson::object();
		c["time"] = FixFloat(change.time);
		DataFieldJson::Write(c, change.action);
		bullet["changes"].push_back(std::move(c));
	}
	return bullet;
}

ojson ToJson(const WeaponData& w) {
	ojson j = ojson::object();

	if (!w.displayName.empty()) { j["displayName"] = w.displayName; }
	j["modelName"] = w.modelName;
	if (!w.modelOffset.IsDefault()) {
		const auto& o = w.modelOffset;
		ojson m = ojson::object();
		m["scale"] = FixFloat(o.scale);
		m["rotate"] = Vec3(o.rotate);
		m["translate"] = Vec3(o.translate);
		if (o.useMuzzle) { m["muzzle"] = Vec3(o.muzzle); }
		if (o.HasColor()) { m["color"] = Vec3(o.color); }
		j["modelOffset"] = m;
	}
	if (!w.description.empty()) { j["description"] = w.description; }
	j["weight"] = FixFloat(w.stats.weight);
	j["shootCoolTime"] = FixFloat(w.stats.shootCoolTime);
	j["maxCharge"] = FixFloat(w.stats.maxCharge);
	j["chargeTime"] = FixFloat(w.stats.chargeTime);
	if (w.stats.spread > 0.0f) { j["spread"] = FixFloat(w.stats.spread); } // 使う武器だけ書く

	// 弾
	j["bullet"] = BulletToJson(w.bullet);

	// 武器の性質
	ojson weaponTraits = ojson::object();
	if (w.traits.multiShot) {
		const auto& m = *w.traits.multiShot;
		weaponTraits["multiShot"] = { { "count", int(m.count) }, { "maxAngle", FixFloat(m.maxAngle) }, { "random", m.random } };
	}
	if (w.traits.charge) {
		weaponTraits["charge"] = { { "time", FixFloat(w.traits.charge->time) }, { "damage", FixFloat(w.traits.charge->damage) } };
	}
	if (w.traits.burst) {
		weaponTraits["burst"] = { { "count", w.traits.burst->count }, { "interval", FixFloat(w.traits.burst->interval) } };
	}
	if (w.traits.rampUp) {
		const auto& r = *w.traits.rampUp;
		weaponTraits["rampUp"] = { { "stepRate", FixFloat(r.stepRate) }, { "minRate", FixFloat(r.minRate) }, { "resetTime", FixFloat(r.resetTime) } };
	}
	if (w.traits.areaAttack) {
		const auto& a = *w.traits.areaAttack;
		weaponTraits["areaAttack"] = {
			{ "radius", FixFloat(a.radius) }, { "delay", FixFloat(a.delay) }, { "duration", FixFloat(a.duration) },
			{ "hitInterval", FixFloat(a.hitInterval) }, { "offset", FixFloat(a.offset) } };
		if (a.lob) {
			weaponTraits["areaAttack"]["lob"] = { { "height", FixFloat(a.lob->height) } };
		}
	}
	if (!weaponTraits.empty()) { j["traits"] = weaponTraits; }

	j["rarity"] = w.rarity;
	ItemTagJson::Write(j, w.tags);
	return j;
}

float EstimateRange(const BulletData& b) {
	if (b.traits.move.beam) { return b.traits.move.beam->length; }
	if (b.traits.move.orbit) { return b.traits.move.orbit->radius; }
	if (b.traits.move.boomerang) { return b.traits.move.boomerang->distance; }

	// Bullet::Update と同じく、途中変化を進めてから、加速を毎フレーム速度に掛けて1/60秒分進む
	const float rate = (b.traits.move.accel && !b.traits.move.wave) ? b.traits.move.accel->rate : 1.0f;
	Vector2 direction{ 1.0f, 0.0f };
	BulletChangeRunner changeRunner;
	changeRunner.Start(b.changes, direction);
	Vector2 velocity = direction * b.speed;
	Vector2 position{};
	float range = 0.0f;	// 撃った位置からいちばん離れた距離(曲がって戻ることもあるため)
	for (int i = 0; i < b.lifeTime; ++i) {
		// 狙い直しは向きを変えないとみなす。分裂したら、まっすぐ進む弾で見る
		if (const SplitChange* split = changeRunner.Update(kFrameTime, position, std::nullopt, velocity)) {
			velocity = changeRunner.GetDirection() * split->speed;
		}
		velocity *= rate;
		position += velocity * kFrameTime;
		range = (std::max)(range, Length(position));
		if (range >= kMaxRange) { return kMaxRange; }
	}
	return range;
}

std::vector<DataIssue> ValidateBullet(const BulletData& b) {
	std::vector<DataIssue> issues;
	auto error = [&](std::string m) { issues.push_back({ true, std::move(m) }); };
	auto warn = [&](std::string m) { issues.push_back({ false, std::move(m) }); };

	const auto& t = b.traits;

	if (b.speed <= 0.0f) { error("弾速は0より大きくしてください"); }
	if (b.lifeTime <= 0) { error("弾の寿命は1フレーム以上にしてください"); }
	if (b.radius <= 0.0f) { error("弾の大きさは0より大きくしてください"); }
	if (b.damage < 0.0f) { warn("ダメージが負の値です(回復になります)"); }

	// 弾の性質
	const bool hasOrbit = t.move.orbit.has_value();
	const bool hasWave = t.move.wave.has_value();
	if (hasOrbit && (hasWave || t.move.accel || t.onHitWall.ricochet)) {
		warn("軌道弾は、蛇行・加速・跳弾が効きません");
	} else if (hasWave && (t.move.accel || t.onHitWall.ricochet)) {
		warn("蛇行弾は、加速・跳弾が効きません");
	}
	if (hasOrbit && t.move.orbit->radius <= 0.0f) { warn("軌道の半径が0以下です"); }
	if (t.move.boomerang) {
		const auto& bm = *t.move.boomerang;
		if (bm.distance <= 0.0f) { error("ブーメランの飛ぶ距離は0より大きくしてください"); }
		if (bm.returnSpeed <= 0.0f) { error("ブーメランの戻る速さは0より大きくしてください(戻ってこなくなります)"); }
		if (hasOrbit) { warn("軌道弾は、ブーメランが効きません"); }
		if (hasWave || t.move.accel || t.onHitWall.ricochet) { warn("ブーメランは、蛇行・加速・跳弾が効きません"); }
		if (t.onHitEnemy.piercing) { warn("ブーメランはもともと敵を突き抜けるため、貫通は効きません"); }
		if (bm.distance > 0.0f && b.speed > 0.0f) {
			// 行き(止まるまで) = 2 * 距離 / 弾速 、帰りは同じ割合で戻る速さまで加速するので少なくとも同じくらいかかる
			const float outFrames = 2.0f * bm.distance / b.speed * 60.0f;
			if (float(b.lifeTime) < outFrames * 2.0f) {
				warn(std::format("弾の寿命({}フレーム)が短く、戻ってくる前に消えることがあります(目安 {}フレーム以上)", b.lifeTime, int(outFrames * 2.0f)));
			}
		}
	}
	if (t.move.accel && t.move.accel->rate <= 0.0f) { error("加速率は0より大きくしてください(毎フレーム速度に掛けます)"); }
	if (t.onHitAnything.explode) {
		if (t.onHitAnything.explode->radius <= 0.0f) { error("爆発の半径は0より大きくしてください"); }
		if (t.onHitAnything.explode->damage < 0.0f) { error("爆発のダメージは0以上にしてください"); }
	}
	if (t.onHitWall.ricochet && t.onHitWall.ricochet->count < 1) { warn("跳弾の回数が0以下です"); }
	if (t.onHitEnemy.piercing && t.onHitEnemy.piercing->count < 0) { error("貫通回数は0以上にしてください"); }
	if (t.onHitEnemy.piercing && t.onHitEnemy.piercing->hitInterval < 0.0f) { error("貫通弾の同じ敵へのヒット間隔は0以上にしてください"); }
	if (t.onHitEnemy.burn && t.onHitEnemy.burn->stack <= 0.0f) { warn("炎上の蓄積量が0以下のため、炎上しません"); }
	if (t.onHitEnemy.freeze && t.onHitEnemy.freeze->stack <= 0.0f) { warn("凍結のスタック数が0以下のため、凍結しません"); }

	if (t.move.beam) {
		if (b.lifeTime < kMinBeamLifeTime) { error(std::format("光線の寿命は{}フレーム以上にしてください(当たる前に消えます)", kMinBeamLifeTime)); }
		if (hasOrbit || hasWave || t.move.accel || t.move.boomerang || t.move.homing || t.onHitWall.ricochet || !b.changes.empty()) {
			warn("光線は、ほかの移動・跳弾・途中変化が効きません");
		}
		if (t.onHitAnything.explode) { warn("光線は、爆発が効きません"); }
		if (t.around.pull || t.around.eraseBullet) { warn("光線は、引き寄せと、弾を消す効果が効きません"); }
	}
	if (t.move.homing) {
		if (hasOrbit || t.move.boomerang) { warn("軌道弾・ブーメランは、追尾が効きません"); }
		if (!b.changes.empty()) { warn("途中変化で向きや速さを変えると、追尾で曲がった向きが戻ることがあります"); }
	}

	// 途中変化
	if (!b.changes.empty() && (hasOrbit || t.move.boomerang)) { warn("軌道弾・ブーメランは、途中変化が効きません"); }
	const float lifeSeconds = float(b.lifeTime) * kFrameTime;
	for (const BulletChange& change : b.changes) {
		if (change.time >= lifeSeconds) {
			warn(std::format("{:.2f}秒の途中変化は、弾の寿命({:.2f}秒)が先に切れるため起こりません", change.time, lifeSeconds));
		}
	}
	const double splitTotal = GetSplitTotal(b.changes);
	if (splitTotal > kMaxSplitTotal) { warn(std::format("分裂で、1発が{:.0f}発まで増えます(重くなることがあります)", splitTotal)); }

	return issues;
}

std::vector<DataIssue> Validate(const WeaponData& w) {
	std::vector<DataIssue> issues;
	auto error = [&](std::string m) { issues.push_back({ true, std::move(m) }); };
	auto warn = [&](std::string m) { issues.push_back({ false, std::move(m) }); };

	if (w.modelName.empty()) { error("モデルが選ばれていません"); }
	if (w.modelOffset.scale <= 0.0f) { error("モデルの大きさの倍率は0より大きくしてください"); }
	if (w.stats.shootCoolTime <= 0.0f) { warn("クールタイムが0以下です(毎フレーム発射します)"); }
	if (w.stats.spread < 0.0f) { error("ブレは0以上にしてください"); }

	if (w.stats.chargeTime <= 0.0f) { error("1発分のチャージ時間は0より大きくしてください"); }
	if (w.stats.maxCharge < 1.0f) { warn("最大チャージが1未満のため、撃てません"); }

	// 武器の性質
	if (w.traits.multiShot) {
		const auto& m = *w.traits.multiShot;
		if (m.count < 2) { warn("同時発射数が1以下です(単発と同じ)"); }
		if (m.count >= 2 && m.maxAngle <= 0.0f) { warn("拡散角度が0以下のため、全弾が同じ向きに飛びます"); }
	}
	if (w.traits.charge) {
		if (w.traits.charge->time <= 0.0f) { error("溜め時間は0より大きくしてください"); }
	}
	if (w.traits.burst) {
		const auto& bu = *w.traits.burst;
		if (bu.count < 2) { warn("バースト回数が1以下です(単発と同じ)"); }
		if (bu.interval <= 0.0f) { warn("バーストの間隔が0以下です"); }
		const float total = float((std::max)(bu.count - 1, 0)) * bu.interval;
		if (w.stats.shootCoolTime < total) {
			warn(std::format("クールタイム({:.2f}秒)がバーストの所要時間({:.2f}秒)より短く、次の射撃と重なります", w.stats.shootCoolTime, total));
		}
	}
	if (w.traits.rampUp) {
		const auto& r = *w.traits.rampUp;
		if (r.stepRate <= 0.0f || r.stepRate > 1.0f) { error("連射加速の1発ごとの倍率は0より大きく1以下にしてください"); }
		if (r.minRate <= 0.0f || r.minRate > 1.0f) { error("連射加速の最短の倍率は0より大きく1以下にしてください"); }
		if (r.resetTime <= w.stats.shootCoolTime) {
			warn(std::format("連射加速の戻るまでの時間({:.2f}秒)がクールタイム({:.2f}秒)以下のため、撃ち続けても速くなりません", r.resetTime, w.stats.shootCoolTime));
		}
		if (w.traits.burst) { warn("バーストと連射加速を両方使うと、バーストの1発ごとに速くなります"); }
	}
	if (w.traits.areaAttack) {
		const auto& a = *w.traits.areaAttack;
		if (a.radius <= 0.0f) { error("範囲攻撃の半径は0より大きくしてください"); }
		if (a.delay < 0.0f || a.duration < 0.0f) { error("範囲攻撃の時間は0以上にしてください"); }
		if (a.duration > 0.0f && a.hitInterval <= 0.0f) { warn("範囲攻撃の当たる間隔が0以下のため、残っている間は毎フレーム当たります"); }
		if (w.traits.multiShot) { warn("範囲攻撃を置く武器は、同時発射が効きません"); }
		if (a.lob && a.delay <= 0.0f) { warn("判定が出るまでの時間が0のため、弓なりの弾は見えません(飛ぶ時間 = 判定が出るまで)"); }
		const auto& bt = w.bullet.traits;
		const bool hasBulletTrait = bt.move.orbit || bt.move.wave || bt.move.accel || bt.move.boomerang || bt.onHitAnything.explode ||
			bt.onHitWall.ricochet || bt.onHitEnemy.piercing || bt.onHitEnemy.slow || bt.onHitEnemy.volt ||
			bt.move.homing || bt.move.beam || bt.around.pull || bt.around.eraseBullet;
		if (hasBulletTrait) { warn("範囲攻撃を置く武器は弾を撃たないため、弾の性質(移動・ヒット時)は効きません"); }
	}

	// 弾
	const std::vector<DataIssue> bulletIssues = ValidateBullet(w.bullet);
	issues.insert(issues.end(), bulletIssues.begin(), bulletIssues.end());

	return issues;
}

} // namespace WeaponSerializer
