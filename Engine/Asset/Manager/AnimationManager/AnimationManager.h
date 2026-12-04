#pragma once
#include "Engine/Asset/Resource/Animation.h"
#include <memory>
#include <string>
#include <functional>
#include <unordered_map>
#include <vector>

class AnimationManager {
public:
	// 一度読んだファイルはキャッシュから複製して返す(ディスク読み込みと解析は初回だけ)
	// 返すのは呼び出しごとの複製なので、受け取った側で isLoop や speed を変えても他に影響しない
	std::vector<std::shared_ptr<Animation>> Load(const std::string& directoryPath, const std::string& filename, const std::function<uint32_t()>& generateID);

private:
	// ファイルから読み込んで解析する(キャッシュなし)
	std::vector<std::shared_ptr<Animation>> LoadFromFile(const std::string& filePath, const std::function<uint32_t()>& generateID);

	// ファイルパスごとの解析済みアニメーション(元データ。外には渡さない)
	std::unordered_map<std::string, std::vector<std::shared_ptr<Animation>>> cache_;
};

