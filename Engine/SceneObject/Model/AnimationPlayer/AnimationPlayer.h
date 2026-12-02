#pragma once
#include "Engine/Asset/Resource/Animation.h"
#include "Engine/SceneObject/Model/Node.h"
#include "Engine/SceneObject/Model/Skeleton.h"
#include <string>
#include <memory>

class AnimationPlayer {
public:
	// startTime: 再生を始めるアニメーション内の時間(秒)
	AnimationPlayer(std::shared_ptr<Animation> animation, const std::string& rootNodeName, float startTime = 0.0f);
	
	// ノードアニメーション
	void Update(ModelNode& rootNode);

	// ボーンアニメーション
	void Update(Skeleton& skeleton);

	// アニメーション変更
	// startTime: 再生を始めるアニメーション内の時間(秒)
	// restart: 再生中(切替中)と同じアニメーションなら、startTimeから再生し直す(falseなら何もしない)
	void ChangeAnimation(std::shared_ptr<Animation> animation, float duration, float startTime = 0.0f, bool restart = false);
	
	// アニメーション終了済み
	bool IsAnimationEnded();

private:
	// ループ設定に合わせて時間を進める
	static float AdvanceTime(const Animation& animation, float time, float deltaTime);

	Vector3 CalculateValue(const std::vector<KeyframeVector3>& keyframes, float time);
	Quaternion CalculateValue(const std::vector<KeyframeQuaternion>& keyframes, float time);

	float animationTime_ = 0.0f;
	
	NodeAnimation nodeAnim_;
	std::shared_ptr<Animation> animation_ = nullptr;
	std::shared_ptr<Animation> nextAnimation_ = nullptr;

	float nextAnimationTime_ = 0;
	float blendTime_ = 0;
	float blendDuration_ = 0;
};

