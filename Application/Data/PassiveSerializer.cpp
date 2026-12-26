#include "Data/PassiveSerializer.h"
#include "Data/ItemTagJson.h"
#include "Objects/Item/Passive/PassiveText.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <format>

namespace {

using json = nlohmann::json;
using ojson = nlohmann::ordered_json;

constexpr const char* kEffectTypeKey = "type";

// 条件の名前(PassiveTrigger の順)
constexpr std::array<const char*, size_t(PassiveTrigger::Count)> kTriggerNames = { "hit", "dealDamage", "eliminate", "dodge", "switchWeapon" };

// float を最短の表記で数値にする(WeaponSerializer と同じ)
ojson F(float v) {
	if (!std::isfinite(v)) { return 0.0; }
	char buffer[64];
	const auto result = std::to_chars(buffer, buffer + sizeof(buffer), v);
	std::string text(buffer, result.ptr);
	if (text.find_first_of(".eE") == std::string::npos) { text += ".0"; }
	return ojson::parse(text);
}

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

// ---- 値1つ分の読み書き(効果の Fields から呼ばれる) ----
void ReadField(const json& j, const PassiveField& field, float& value) {
	value = std::clamp(Get(j, field.key, value), field.min, field.max);
}
void ReadField(const json& j, const PassiveField& field, int& value) {
	value = std::clamp(Get(j, field.key, value), int(field.min), int(field.max));
}
void ReadField(const json& j, const PassiveField& field, Vector4& value) {
	const auto c = Get<std::vector<float>>(j, field.key, {});
	if (c.size() == 4) { value = { c[0], c[1], c[2], c[3] }; }
}

ojson WriteField(float value) { return F(value); }
ojson WriteField(int value) { return value; }
ojson WriteField(const Vector4& value) { return ojson::array({ F(value.x), F(value.y), F(value.z), F(value.w) }); }

// ---- 効果 ----

// "type" と同じ名前の効果を、一覧(variant)から探して読み込む。I: 調べる番号
template <class Variant, size_t I = 0>
void ReadEffect(const json& j, const std::string& type, std::vector<Variant>& out) {
	if constexpr (I < std::variant_size_v<Variant>) {
		using Effect = std::variant_alternative_t<I, Variant>;
		if (type == Effect::kType) {
			Effect effect;
			Effect::Fields(effect, [&j](const PassiveField& field, auto& value) { ReadField(j, field, value); });
			out.push_back(effect);
			return;
		}
		ReadEffect<Variant, I + 1>(j, type, out);
	}
}

template <class Variant>
std::vector<Variant> ReadEffects(const json& parent, const char* key) {
	std::vector<Variant> effects;
	const auto it = parent.find(key);
	if (it == parent.end() || !it->is_array()) { return effects; }
	for (const json& j : *it) {
		if (j.is_object()) { ReadEffect(j, Get<std::string>(j, kEffectTypeKey, ""), effects); }
	}
	return effects;
}

template <class Variant>
ojson WriteEffects(const std::vector<Variant>& effects) {
	ojson array = ojson::array();
	for (const Variant& variant : effects) {
		std::visit([&array](const auto& effect) {
			using Effect = std::decay_t<decltype(effect)>;
			ojson j = ojson::object();
			j[kEffectTypeKey] = Effect::kType;
			Effect::Fields(effect, [&j](const PassiveField& field, const auto& value) { j[field.key] = WriteField(value); });
			array.push_back(std::move(j));
		}, variant);
	}
	return array;
}

// ---- 条件 ----
bool ReadRule(const json& j, PassiveRule& rule) {
	if (!j.is_object()) { return false; }
	const std::string name = Get<std::string>(j, "trigger", "");
	const auto it = std::find(kTriggerNames.begin(), kTriggerNames.end(), name);
	if (it == kTriggerNames.end()) { return false; }

	rule.trigger = PassiveTrigger(it - kTriggerNames.begin());
	rule.chance = std::clamp(Get(j, "chance", rule.chance), 0.0f, 1.0f);
	rule.interval = (std::max)(Get(j, "interval", rule.interval), 0.0f);
	rule.chainFromPassive = Get(j, "chainFromPassive", rule.chainFromPassive);
	rule.effects = ReadEffects<TriggerEffect>(j, "effects");
	return true;
}

ojson WriteRule(const PassiveRule& rule) {
	ojson j = ojson::object();
	j["trigger"] = kTriggerNames[size_t(rule.trigger)];
	j["chance"] = F(rule.chance);
	j["interval"] = F(rule.interval);
	j["chainFromPassive"] = rule.chainFromPassive;
	j["effects"] = WriteEffects(rule.effects);
	return j;
}

} // namespace

namespace PassiveSerializer {

PassiveData FromJson(const std::string& key, const json& j) {
	PassiveData p;
	p.key = key;
	if (!j.is_object()) { return p; }

	p.name = Get<std::string>(j, "name", "");
	p.description = Get<std::string>(j, "description", "");
	p.image = Get<std::string>(j, "image", "");
	p.canAppear = Get(j, "canAppear", p.canAppear);
	p.tags = ItemTagJson::Read(j);
	p.always = ReadEffects<AlwaysEffect>(j, "always");

	const auto rules = j.find("rules");
	if (rules != j.end() && rules->is_array()) {
		for (const json& r : *rules) {
			PassiveRule rule;
			if (ReadRule(r, rule)) { p.rules.push_back(std::move(rule)); }
		}
	}
	return p;
}

ojson ToJson(const PassiveData& p) {
	ojson j = ojson::object();
	j["name"] = p.name;
	j["description"] = p.description;
	j["image"] = p.image;
	j["canAppear"] = p.canAppear;
	ItemTagJson::Write(j, p.tags);
	// 使っていないものは書かない
	if (!p.always.empty()) { j["always"] = WriteEffects(p.always); }
	if (!p.rules.empty()) {
		ojson rules = ojson::array();
		for (const PassiveRule& rule : p.rules) { rules.push_back(WriteRule(rule)); }
		j["rules"] = std::move(rules);
	}
	return j;
}

std::vector<DataIssue> Validate(const PassiveData& p) {
	std::vector<DataIssue> issues;
	auto error = [&](std::string m) { issues.push_back({ true, std::move(m) }); };
	auto warn = [&](std::string m) { issues.push_back({ false, std::move(m) }); };

	if (p.name.empty()) { error("表示名を入力してください"); }
	if (p.image.empty()) {
		error("画像が選ばれていません");
	} else if (std::error_code ec; !std::filesystem::exists(kPassiveImageDir + p.image, ec)) {
		error("画像が見つかりません: " + p.image);
	}
	if (p.description.empty()) { warn("説明が空です"); }
	for (const std::string& key : PassiveText::FindUnknownKeys(p)) {
		warn("説明文の {" + key + "} に入る値がありません");
	}
	if (p.always.empty() && p.rules.empty()) { warn("効果がありません"); }

	for (size_t i = 0; i < p.rules.size(); ++i) {
		const PassiveRule& rule = p.rules[i];
		const std::string label = std::format("条件{}: ", i + 1);
		if (rule.effects.empty()) { warn(label + "効果がありません"); }
		if (rule.chance <= 0.0f) { warn(label + "発動する確率が0のため、発動しません"); }

		const bool shoots = std::any_of(rule.effects.begin(), rule.effects.end(),
			[](const TriggerEffect& e) { return std::holds_alternative<ShootEffect>(e) || std::holds_alternative<BlastEffect>(e); });
		if (rule.trigger == PassiveTrigger::DealDamage && rule.chainFromPassive && shoots && rule.interval <= 0.0f) {
			error(label + "出した弾や爆発が当たるたびにまた発動し、増え続けます。「パッシブの弾でも発動」を外すか、次に発動できるまでの時間を入れてください");
		}
		if (rule.trigger == PassiveTrigger::Dodge && rule.interval <= 0.0f) {
			warn(label + "回避中は、攻撃と重なっている間ずっと発動します。次に発動できるまでの時間を入れてください");
		}
		if (rule.trigger == PassiveTrigger::SwitchWeapon && rule.interval <= 0.0f) {
			warn(label + "武器を持ち替えるたびに、何度でも発動します。次に発動できるまでの時間を入れてください");
		}
	}
	return issues;
}

} // namespace PassiveSerializer
