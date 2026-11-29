#pragma once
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

	// アニメーションの名前一覧。読めない・アニメーションが無いときは空
	inline std::vector<std::string> Read(const std::string& path) {
		std::vector<std::string> names;
		try {
			const std::filesystem::path p(path);
			const std::string ext = p.extension().string();
			std::ifstream file(path, std::ios::binary);
			if (!file.is_open()) { return names; }

			nlohmann::json root;
			if (ext == ".glb") {
				// 12バイトのヘッダのあと、最初のチャンクが JSON
				uint32_t header[3] = {};
				uint32_t chunk[2] = {};
				file.read(reinterpret_cast<char*>(header), sizeof(header));
				file.read(reinterpret_cast<char*>(chunk), sizeof(chunk));
				if (!file || std::memcmp(&header[0], "glTF", 4) != 0) { return names; }
				if (chunk[1] != detail::kChunkJson || chunk[0] == 0 || chunk[0] > detail::kMaxJsonSize) { return names; }

				std::string text(chunk[0], '\0');
				file.read(text.data(), std::streamsize(text.size()));
				if (!file) { return names; }
				root = nlohmann::json::parse(text);
			} else if (ext == ".gltf") {
				file >> root;
			} else {
				return names;
			}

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

	// 表示用の短い名前("CharacterArmature|Death" → "Death")。名前が無いときは "(名前なし)"
	inline std::string ShortName(const std::string& name) {
		if (name.empty()) { return "(名前なし)"; }
		const size_t bar = name.find_last_of('|');
		if (bar == std::string::npos || bar + 1 >= name.size()) { return name; }
		return name.substr(bar + 1);
	}
}
