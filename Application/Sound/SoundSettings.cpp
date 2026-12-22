#include "SoundSettings.h"
#include "Data/JsonFormat.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace {
	// ファイルのキー
	const char* KeyOf(SoundCategory category) {
		return category == SoundCategory::BGM ? "bgmVolume" : "seVolume";
	}
}

SoundSettings& SoundSettings::Get() {
	static SoundSettings instance;
	return instance;
}

SoundSettings::SoundSettings() {
	Load();
}

void SoundSettings::SetVolume(SoundCategory category, float volume) {
	float& current = volumes_[size_t(category)];
	const float clamped = std::clamp(volume, 0.0f, kMaxVolume);
	if (clamped != current) {
		current = clamped;
		isDirty_ = true;
	}
}

void SoundSettings::StepVolume(SoundCategory category, int step) {
	// 段階の境目にそろえる(小数の誤差がたまらないように)
	const float steps = std::round(GetVolume(category) / kVolumeStep) + float(step);
	SetVolume(category, steps * kVolumeStep);
}

void SoundSettings::Load() {
	std::ifstream file(kFilePath);
	if (!file) { return; } // まだ保存していなければ既定の音量
	nlohmann::ordered_json json = nlohmann::ordered_json::parse(file, nullptr, false);
	if (json.is_discarded() || !json.is_object()) { return; } // 壊れたファイルは無視

	for (SoundCategory category : { SoundCategory::BGM, SoundCategory::SE }) {
		if (auto it = json.find(KeyOf(category)); it != json.end() && it->is_number()) {
			volumes_[size_t(category)] = std::clamp(it->get<float>(), 0.0f, kMaxVolume);
		}
	}
}

void SoundSettings::Save() {
	if (!isDirty_) { return; }

	nlohmann::ordered_json json = nlohmann::ordered_json::object();
	for (SoundCategory category : { SoundCategory::BGM, SoundCategory::SE }) {
		// 段階の値で保存する(0.6000000238 のようにならないよう)
		json[KeyOf(category)] = std::round(double(GetVolume(category)) * 100.0) / 100.0;
	}

	std::error_code ec;
	std::filesystem::create_directories(kFilePath.parent_path(), ec);
	std::ofstream file(kFilePath);
	if (!file) { return; }
	file << DumpJson(json);
	if (file) { isDirty_ = false; }
}
