#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <Externals/nlohmann/json.hpp>

/// <summary>
/// アニメーションの名前を読む(エディタ用)
/// glb、gltfのみ対応
/// </summary>
namespace ModelAnimationNames {

	namespace detail {
		constexpr uint32_t kChunkJson = 0x4E4F534A;          // "JSON"
		constexpr uint32_t kMaxJsonSize = 64u * 1024u * 1024u; // 異常に大きいファイルは読まない
	}

	namespace detail {
		// glTFのJSON部分を読む(glb / gltf)。読めなければ false
		inline bool ReadRoot(const std::string& path, nlohmann::json& root) {
			const std::filesystem::path p(path);
			const std::string ext = p.extension().string();
			std::ifstream file(path, std::ios::binary);
			if (!file.is_open()) { return false; }

			if (ext == ".glb") {
				// 12バイトのヘッダのあと、最初のチャンクが JSON
				uint32_t header[3] = {};
				uint32_t chunk[2] = {};
				file.read(reinterpret_cast<char*>(header), sizeof(header));
				file.read(reinterpret_cast<char*>(chunk), sizeof(chunk));
				if (!file || std::memcmp(&header[0], "glTF", 4) != 0) { return false; }
				if (chunk[1] != kChunkJson || chunk[0] == 0 || chunk[0] > kMaxJsonSize) { return false; }

				std::string text(chunk[0], '\0');
				file.read(text.data(), std::streamsize(text.size()));
				if (!file) { return false; }
				root = nlohmann::json::parse(text);
				return true;
			} else if (ext == ".gltf") {
				file >> root;
				return true;
			}
			return false;
		}
	}

	// アニメーションの名前一覧。読めない・アニメーションが無いときは空
	inline std::vector<std::string> Read(const std::string& path) {
		std::vector<std::string> names;
		try {
			nlohmann::json root;
			if (!detail::ReadRoot(path, root)) { return names; }

			const auto animations = root.find("animations");
			if (animations == root.end() || !animations->is_array()) { return names; }
			for (const auto& animation : *animations) {
				names.push_back(animation.is_object() ? animation.value("name", std::string()) : std::string());
			}
		} catch (...) {
			names.clear();
		}
		return names;
	}

	// アニメーションの元の長さ(秒)の一覧(Read と同じ並び)。分からないものは -1
	// 各チャンネルの時間(入力アクセサ)の最大値から求める
	inline std::vector<float> ReadDurations(const std::string& path) {
		std::vector<float> durations;
		try {
			nlohmann::json root;
			if (!detail::ReadRoot(path, root)) { return durations; }

			const auto animations = root.find("animations");
			const auto accessors = root.find("accessors");
			if (animations == root.end() || !animations->is_array()) { return durations; }
			for (const auto& animation : *animations) {
				float duration = -1.0f;
				const auto samplers = animation.find("samplers");
				if (accessors != root.end() && accessors->is_array() && samplers != animation.end() && samplers->is_array()) {
					for (const auto& sampler : *samplers) {
						const int input = sampler.value("input", -1);
						if (input < 0 || input >= int(accessors->size())) { continue; }
						const auto& accessor = (*accessors)[input];
						const auto max = accessor.find("max");
						if (max != accessor.end() && max->is_array() && !max->empty() && (*max)[0].is_number()) {
							duration = (std::max)(duration, (*max)[0].get<float>());
						}
					}
				}
				durations.push_back(duration);
			}
		} catch (...) {
			durations.clear();
		}
		return durations;
	}

	// 表示用の短い名前("CharacterArmature|Death" → "Death")。名前が無いときは "(名前なし)"
	inline std::string ShortName(const std::string& name) {
		if (name.empty()) { return "(名前なし)"; }
		const size_t bar = name.find_last_of('|');
		if (bar == std::string::npos || bar + 1 >= name.size()) { return name; }
		return name.substr(bar + 1);
	}
}
