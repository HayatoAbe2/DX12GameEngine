#include "Data/WeaponSerializer.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>

namespace {

using json = nlohmann::json;
using ojson = nlohmann::ordered_json;

// 小数点以下での誤差を修正
ojson FixFloat(float v) {
	if (!std::isfinite(v)) { return 0.0; }
	char buffer[64];
	const auto result = std::to_chars(buffer, buffer + sizeof(buffer), v);
	std::string text(buffer, result.ptr);
	// 整数に見える値は.0
	if (text.find_first_of(".eE") == std::string::npos) { text += ".0"; }
	return ojson::parse(text);
}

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

bool IsEnemyWeapon(const std::string& name) {
	constexpr std::string_view suffix = "_Enemy";
	return name.size() > suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
}

WeaponData FromJson(const std::string& name, const json& j) {
	WeaponData w{};
	w.name = name;

	// 既定値
	w.rarity = Rarity::Common;
	w.stats = { 0.5f, 0.5f, 1.0f, 1.0f };
	w.bullet.damage = 1.0f;
	w.bullet.radius = 0.3f;
	w.bullet.speed = 10.0f;
	w.bullet.lifeTime = 60;
	w.bullet.knockback = 0.2f;
	w.bullet.color = { 1.0f, 1.0f, 1.0f, 1.0f };

	if (!j.is_object()) { return w; }

	w.displayName = Get<std::string>(j, "displayName", "");
	w.modelName = Get<std::string>(j, "modelName", "");
	// モデルの補正(書かれていなければ補正なし)
	if (const json* m = Obj(j, "modelOffset")) {
		auto& o = w.modelOffset;
		o.scale = Get(*m, "scale", o.scale);
		o.rotate = GetVec3(*m, "rotate", o.rotate);
		o.translate = GetVec3(*m, "translate", o.translate);
		if (m->contains("muzzle")) {
			o.useMuzzle = true;
			o.muzzle = GetVec3(*m, "muzzle", o.muzzle);
		}
	}
	w.description = Get<std::string>(j, "description", "");
	w.rarity = Get<Rarity>(j, "rarity", Rarity::Common);

	w.stats.weight = Get(j, "weight", w.stats.weight);
	w.stats.shootCoolTime = Get(j, "shootCoolTime", w.stats.shootCoolTime);
	w.stats.maxCharge = Get(j, "maxCharge", w.stats.maxCharge);
	w.stats.chargeTime = Get(j, "chargeTime", w.stats.chargeTime);
	w.stats.spread = Get(j, "spread", w.stats.spread);

	// 弾
	if (const json* bullet = Obj(j, "bullet")) {
		w.bullet.damage = Get(*bullet, "damage", w.bullet.damage);
		w.bullet.radius = Get(*bullet, "radius", w.bullet.radius);
		w.bullet.speed = Get(*bullet, "speed", w.bullet.speed);
		w.bullet.lifeTime = Get(*bullet, "lifeTime", w.bullet.lifeTime);
		w.bullet.knockback = Get(*bullet, "knockback", w.bullet.knockback);

		const auto color = bullet->find("color");
		if (color != bullet->end() && color->is_array() && color->size() >= 3) {
			try {
				w.bullet.color.x = (*color)[0].get<float>();
				w.bullet.color.y = (*color)[1].get<float>();
				w.bullet.color.z = (*color)[2].get<float>();
				w.bullet.color.w = color->size() >= 4 ? (*color)[3].get<float>() : 1.0f;
			} catch (...) {}
		}

		// 弾の性質
		if (const json* traits = Obj(*bullet, "traits")) {
			auto& t = w.bullet.traits;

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
			}

			if (const json* any = Obj(*traits, "onHitAnything")) {
				if (const json* v = Obj(*any, "explode")) {
					Explode o{};
					o.radius = Get(*v, "radius", 3.0f);
					// 未指定なら弾のダメージをそのまま使う
					o.damage = Get(*v, "damage", w.bullet.damage);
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
				if (const json* v = Obj(*enemy, "flame")) {
					Flame o{};
					o.stack = Get(*v, "stack", 1.0f);
					o.interval = Get(*v, "interval", 1.0f);
					o.damage = Get(*v, "damage", 1.0f);
					t.onHitEnemy.flame = o;
				}
				if (const json* v = Obj(*enemy, "freeze")) {
					Freeze o{};
					o.stack = Get(*v, "stack", 1.0f);
					t.onHitEnemy.freeze = o;
				}
				if (const json* v = Obj(*enemy, "volt")) {
					Volt o{};
					o.range = Get(*v, "range", 3.0f);
					o.damage = Get(*v, "damage", 0.5f);
					t.onHitEnemy.volt = o;
				}
			}
		}
	}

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
		j["modelOffset"] = m;
	}
	if (!w.description.empty()) { j["description"] = w.description; }
	j["weight"] = FixFloat(w.stats.weight);
	j["shootCoolTime"] = FixFloat(w.stats.shootCoolTime);
	j["maxCharge"] = FixFloat(w.stats.maxCharge);
	j["chargeTime"] = FixFloat(w.stats.chargeTime);
	if (w.stats.spread > 0.0f) { j["spread"] = FixFloat(w.stats.spread); } // 使う武器だけ書く

	// 弾
	ojson bullet = ojson::object();
	bullet["damage"] = FixFloat(w.bullet.damage);
	bullet["radius"] = FixFloat(w.bullet.radius);
	bullet["speed"] = FixFloat(w.bullet.speed);
	bullet["lifeTime"] = w.bullet.lifeTime;
	bullet["knockback"] = FixFloat(w.bullet.knockback);
	bullet["color"] = ojson::array({ FixFloat(w.bullet.color.x), FixFloat(w.bullet.color.y), FixFloat(w.bullet.color.z), FixFloat(w.bullet.color.w) });

	// 弾の性質
	const auto& t = w.bullet.traits;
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
	if (!move.empty()) { traits["move"] = move; }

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
	if (t.onHitEnemy.flame) {
		const auto& f = *t.onHitEnemy.flame;
		onHitEnemy["flame"] = { { "stack", FixFloat(f.stack) }, { "interval", FixFloat(f.interval) }, { "damage", FixFloat(f.damage) } };
	}
	if (t.onHitEnemy.freeze) {
		onHitEnemy["freeze"] = { { "stack", FixFloat(t.onHitEnemy.freeze->stack) } };
	}
	if (t.onHitEnemy.volt) {
		onHitEnemy["volt"] = { { "range", FixFloat(t.onHitEnemy.volt->range) }, { "damage", FixFloat(t.onHitEnemy.volt->damage) } };
	}
	if (!onHitEnemy.empty()) { traits["onHitEnemy"] = onHitEnemy; }

	if (!traits.empty()) { bullet["traits"] = traits; }
	j["bullet"] = bullet;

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
	return j;
}

float EstimateRange(const WeaponData& w) {
	const auto& b = w.bullet;
	if (b.traits.move.orbit) { return b.traits.move.orbit->radius; }
	if (b.traits.move.boomerang) { return b.traits.move.boomerang->distance; }

	// Bullet::Move と同じく、加速は毎フレーム速度に掛け、1/60秒分進む
	const float rate = (b.traits.move.accel && !b.traits.move.wave) ? b.traits.move.accel->rate : 1.0f;
	float velocity = b.speed;
	float position = 0.0f;
	for (int i = 0; i < b.lifeTime; ++i) {
		velocity *= rate;
		position += velocity / 60.0f;
		if (position >= kMaxRange) { return kMaxRange; }
	}
	return position;
}

std::vector<DataIssue> Validate(const WeaponData& w) {
	std::vector<DataIssue> issues;
	auto error = [&](std::string m) { issues.push_back({ true, std::move(m) }); };
	auto warn = [&](std::string m) { issues.push_back({ false, std::move(m) }); };

	const bool isEnemy = IsEnemyWeapon(w.name);
	const auto& b = w.bullet;
	const auto& t = b.traits;

	if (w.modelName.empty()) { error("モデルが選ばれていません"); }
	if (w.modelOffset.scale <= 0.0f) { error("モデルの大きさの倍率は0より大きくしてください"); }
	if (b.speed <= 0.0f) { error("弾速は0より大きくしてください"); }
	if (b.lifeTime <= 0) { error("弾の寿命は1フレーム以上にしてください"); }
	if (b.radius <= 0.0f) { error("弾の大きさは0より大きくしてください"); }
	if (b.damage < 0.0f) { warn("ダメージが負の値です(回復になります)"); }
	if (w.stats.shootCoolTime <= 0.0f) { warn("クールタイムが0以下です(毎フレーム発射します)"); }
	if (w.stats.spread < 0.0f) { error("ブレは0以上にしてください"); }

	if (!isEnemy) {
		if (w.stats.chargeTime <= 0.0f) { error("プレイヤー武器の1発分のチャージ時間は0より大きくしてください"); }
		if (w.stats.maxCharge < 1.0f) { warn("最大チャージが1未満のため、プレイヤーは撃てません"); }
	}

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
			bt.onHitWall.ricochet || bt.onHitEnemy.piercing || bt.onHitEnemy.slow || bt.onHitEnemy.flame ||
			bt.onHitEnemy.freeze || bt.onHitEnemy.volt;
		if (hasBulletTrait) { warn("範囲攻撃を置く武器は弾を撃たないため、弾の性質(移動・ヒット時)は効きません"); }
	}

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

	return issues;
}

} // namespace WeaponSerializer
