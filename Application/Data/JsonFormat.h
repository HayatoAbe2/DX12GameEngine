#pragma once
#include <charconv>
#include <cmath>
#include <regex>
#include <string>
#include <Externals/nlohmann/json.hpp>

/// <summary>
/// float を最短の表記で数値にする(0.1f が 0.10000000149 にならないように)
/// </summary>
inline nlohmann::ordered_json JsonFloat(float v) {
	if (!std::isfinite(v)) { return 0.0; }
	char buffer[64];
	const auto result = std::to_chars(buffer, buffer + sizeof(buffer), v);
	std::string text(buffer, result.ptr);
	// 整数に見える値は.0
	if (text.find_first_of(".eE") == std::string::npos) { text += ".0"; }
	return nlohmann::ordered_json::parse(text);
}

/// <summary>
/// 保存用のJSON文字列を作る。インデントは4スペース、
/// 数値だけの配列(色など)は既存のファイルと同じく1行にまとめる。
/// </summary>
inline std::string DumpJson(const nlohmann::ordered_json& j) {
	const std::string text = j.dump(4);

	static const std::regex numberArray(R"(\[\s*(-?\d[^\[\]"]*?)\s*\])");
	static const std::regex separator(R"(\s*,\s*)");

	std::string out;
	out.reserve(text.size());
	size_t last = 0;
	for (auto it = std::sregex_iterator(text.begin(), text.end(), numberArray); it != std::sregex_iterator(); ++it) {
		const std::smatch& m = *it;
		out.append(text, last, size_t(m.position()) - last);
		out += "[" + std::regex_replace(m[1].str(), separator, ", ") + "]";
		last = size_t(m.position()) + size_t(m.length());
	}
	out.append(text, last, std::string::npos);
	return out;
}
