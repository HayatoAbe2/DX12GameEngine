#include "PassiveText.h"
#include <algorithm>
#include <cmath>
#include <format>

namespace {
	constexpr float kPercent = 100.0f;
	constexpr const char* kDiffSuffix = ":diff";	// 名前の後ろに付けると、100%との差になる
	constexpr float kDiffRound = 100.0f;			// 差は小数第2位までにする(引き算の誤差を文字に出さない)

	std::string ToText(const PassiveField& field, float value) {
		return field.isRate ? std::format("{:g}%", value * kPercent) : std::format("{:g}", value);
	}
	std::string ToText(const PassiveField&, int value) {
		return std::format("{}", value);
	}

	// 100%を基準にした倍率か(確率は最大が100%なので、差を出しても意味がない)
	bool HasDiff(const PassiveField& field) { return field.isRate && field.max > 1.0f; }

	// 100%との差(1.3も0.7も「30%」。上昇か短縮かは説明文に書く)
	std::string ToDiffText(float value) {
		const float diff = std::abs(value * kPercent - kPercent);
		return std::format("{:g}%", std::round(diff * kDiffRound) / kDiffRound);
	}

	// 説明文を「ふつうの文字」と「{名前}」に分けて、順に渡す
	template <class OnText, class OnKey>
	void Split(const std::string& text, OnText onText, OnKey onKey) {
		size_t pos = 0;
		while (pos < text.size()) {
			const size_t open = text.find('{', pos);
			const size_t close = open == std::string::npos ? std::string::npos : text.find('}', open);
			if (close == std::string::npos) { break; }
			onText(text.substr(pos, open - pos));
			onKey(text.substr(open + 1, close - open - 1));
			pos = close + 1;
		}
		if (pos < text.size()) { onText(text.substr(pos)); }
	}

	const PassiveText::Value* Find(const std::vector<PassiveText::Value>& values, const std::string& key) {
		const auto it = std::find_if(values.begin(), values.end(), [&](const PassiveText::Value& v) { return v.key == key; });
		return it == values.end() ? nullptr : &*it;
	}
}

namespace PassiveText {

	std::vector<Value> CollectValues(const PassiveData& data) {
		std::vector<Value> values;
		auto add = [&values](const std::string& key, std::string text, std::string label) {
			std::string unique = key;
			for (int n = 2; Find(values, unique); ++n) { unique = key + std::to_string(n); }
			values.push_back({ unique, std::move(text), std::move(label) });
			return unique; // 実際に付いた名前
		};
		auto addEffect = [&add](const auto& variant) {
			std::visit([&add](const auto& effect) {
				using Effect = std::decay_t<decltype(effect)>;
				Effect::Fields(effect, [&add](const PassiveField& field, const auto& value) {
					// 色は文字にできない
					if constexpr (!std::is_same_v<std::decay_t<decltype(value)>, Vector4>) {
						const std::string label = std::string(Effect::kLabel) + ": " + field.label;
						const std::string key = add(field.key, ToText(field, value), label);
						if (HasDiff(field)) { add(key + kDiffSuffix, ToDiffText(float(value)), label + "(100%との差)"); }
					}
				});
			}, variant);
		};

		for (const AlwaysEffect& effect : data.always) { addEffect(effect); }
		for (const PassiveRule& rule : data.rules) {
			add("triggerChance", std::format("{:g}%", rule.chance * kPercent), "条件: 発動する確率");
			add("interval", std::format("{:g}", rule.interval), "条件: 次に発動できるまでの時間(秒)");
			for (const TriggerEffect& effect : rule.effects) { addEffect(effect); }
		}
		return values;
	}

	std::string Format(const PassiveData& data) {
		const std::vector<Value> values = CollectValues(data);
		std::string result;
		Split(data.description,
			[&](const std::string& text) { result += text; },
			[&](const std::string& key) {
				const Value* value = Find(values, key);
				result += value ? value->text : "{" + key + "}";
			});
		return result;
	}

	std::vector<std::string> FindUnknownKeys(const PassiveData& data) {
		const std::vector<Value> values = CollectValues(data);
		std::vector<std::string> unknown;
		Split(data.description,
			[](const std::string&) {},
			[&](const std::string& key) { if (!Find(values, key)) { unknown.push_back(key); } });
		return unknown;
	}
}
