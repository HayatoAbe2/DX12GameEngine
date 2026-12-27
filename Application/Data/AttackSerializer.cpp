#include "Data/AttackSerializer.h"
#include "Data/DataFieldJson.h"
#include <algorithm>
#include <array>
#include <format>

namespace {

using json = nlohmann::json;
using ojson = nlohmann::ordered_json;

// 狙い方の名前(ShotAim の順)
constexpr std::array<const char*, size_t(ShotAim::Count)> kAimNames = { 
	"target",	// 相手を狙い続ける
	"locked",	// 撃ち始めた時の角度で固定
	"fixed"		// 相手に関係なく固定の向き
};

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

// 形が分からない発射は使わない
bool ReadShot(const json& j, AttackShot& shot) {
	if (!j.is_object()) { return false; }
	const auto shape = j.find("shape");
	if (shape == j.end() || !shape->is_object()) { return false; }
	if (!DataFieldJson::Read(*shape, shot.shape)) { return false; }

	shot.bulletName = Get<std::string>(j, "bullet", "");
	shot.startTime = (std::max)(Get(j, "startTime", shot.startTime), 0.0f);
	shot.repeatCount = (std::max)(Get(j, "repeatCount", shot.repeatCount), 1);
	shot.interval = (std::max)(Get(j, "interval", shot.interval), 0.0f);
	shot.angle = Get(j, "angle", shot.angle);
	shot.angleStep = Get(j, "angleStep", shot.angleStep);
	shot.speedStep = Get(j, "speedStep", shot.speedStep);

	const auto aim = std::find(kAimNames.begin(), kAimNames.end(), Get<std::string>(j, "aim", ""));
	if (aim != kAimNames.end()) { shot.aim = ShotAim(aim - kAimNames.begin()); }
	return true;
}

ojson WriteShot(const AttackShot& shot) {
	const AttackShot defaults;
	ojson j = ojson::object();
	// 召喚は、弾と狙い方を使わない
	if (shot.UsesBullet()) {
		j["bullet"] = shot.bulletName;
		j["aim"] = kAimNames[size_t(shot.aim)];
	}

	// 既定値と違うものだけ書く
	auto write = [&j](const char* key, auto value, auto defaultValue) {
		if (value != defaultValue) { j[key] = DataFieldJson::WriteField(value); }
		};
	write("startTime", shot.startTime, defaults.startTime);
	write("repeatCount", shot.repeatCount, defaults.repeatCount);
	write("interval", shot.interval, defaults.interval);
	write("angle", shot.angle, defaults.angle);
	write("angleStep", shot.angleStep, defaults.angleStep);
	write("speedStep", shot.speedStep, defaults.speedStep);

	ojson shape = ojson::object();
	DataFieldJson::Write(shape, shot.shape);
	j["shape"] = std::move(shape);
	return j;
}

} // namespace

namespace AttackSerializer {

AttackData FromJson(const std::string& key, const json& j) {
	AttackData attack;
	attack.key = key;
	attack.name = key;
	if (!j.is_object()) { return attack; }

	attack.name = Get<std::string>(j, "name", key);
	attack.waitTime = (std::max)(Get(j, "waitTime", attack.waitTime), 0.0f);
	attack.moveSpeedRate = (std::max)(Get(j, "moveSpeedRate", attack.moveSpeedRate), 0.0f);

	const auto shots = j.find("shots");
	if (shots != j.end() && shots->is_array()) {
		for (const json& s : *shots) {
			AttackShot shot;
			if (ReadShot(s, shot)) { attack.shots.push_back(std::move(shot)); }
		}
	}
	return attack;
}

ojson ToJson(const AttackData& attack) {
	ojson j = ojson::object();
	j["name"] = attack.name;
	j["waitTime"] = JsonFloat(attack.waitTime);
	j["moveSpeedRate"] = JsonFloat(attack.moveSpeedRate);
	j["shots"] = ojson::array();
	for (const AttackShot& shot : attack.shots) { j["shots"].push_back(WriteShot(shot)); }
	return j;
}

std::vector<DataIssue> Validate(const AttackData& attack) {
	std::vector<DataIssue> issues;
	auto warn = [&](std::string m) { issues.push_back({ false, std::move(m) }); };

	if (attack.shots.empty()) { warn("発射がありません"); }
	for (size_t i = 0; i < attack.shots.size(); ++i) {
		const AttackShot& shot = attack.shots[i];
		const std::string label = std::format("発射{}: ", i + 1);
		if (shot.repeatCount > 1 && shot.interval <= 0.0f) { warn(label + "間隔が0のため、すべて同時に撃ちます"); }
		if (std::holds_alternative<AreaShape>(shot.shape) && shot.aim == ShotAim::Fixed) {
			warn(label + "範囲攻撃は相手の足元に置くため、決まった向きは効きません");
		}
	}
	return issues;
}

} // namespace AttackSerializer
