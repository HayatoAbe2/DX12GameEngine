#include "AnimationPlayer.h"
#include <cmath>
#include <algorithm>
#include "Engine/Contexts/GameContext/GameContext.h"

AnimationPlayer::AnimationPlayer(std::shared_ptr<Animation> animation, const std::string& rootNodeName, float startTime) {
	animation_ = animation;
	nodeAnim_ = animation_->nodeAnimations[rootNodeName];
	animationTime_ = AdvanceTime(*animation_, startTime, 0.0f);
}

float AnimationPlayer::AdvanceTime(const Animation& animation, float time, float deltaTime) {
	time += deltaTime * animation.speed;
	if (animation.duration <= 0.0f) { return 0.0f; }
	if (animation.isLoop) {
		// ループ
		time = std::fmod(time, animation.duration);
		if (time < 0.0f) { time += animation.duration; }
		return time;
	}
	// 非ループは最後で止める
	return std::clamp(time, 0.0f, animation.duration);
}

void AnimationPlayer::Update(ModelNode& rootNode) {
	// (以前はループ設定に関係なくループしていた)
	animationTime_ = AdvanceTime(*animation_, animationTime_, GameContext::GetInstance().GetDeltatime());

	Vector3 translate = CalculateValue(nodeAnim_.translate, animationTime_);
	Quaternion rotate = Normalize(CalculateValue(nodeAnim_.rotate, animationTime_));
	Vector3 scale = CalculateValue(nodeAnim_.scale, animationTime_);

	rootNode.localMatrix = MakeAffineMatrix(scale, rotate, translate);
}

void AnimationPlayer::Update(Skeleton& skeleton) {
	float deltaTime = GameContext::GetInstance().GetDeltatime();
	animationTime_ = AdvanceTime(*animation_, animationTime_, deltaTime);

	// 次のアニメーションへの補間
	if (nextAnimation_) {
		// (以前は補間中だけループしていた)
		nextAnimationTime_ = AdvanceTime(*nextAnimation_, nextAnimationTime_, deltaTime);
		blendTime_ += deltaTime;
	}

	float t = 0;
	if (nextAnimation_) {
		t = (std::min)(blendTime_ / blendDuration_, 1.0f);
	}

	for (Joint& joint : skeleton.joints) {
		auto currentIt = animation_->nodeAnimations.find(joint.name);
		// 現在アニメーションに存在しないJointは触らない 
		if (currentIt == animation_->nodeAnimations.end()) {
			continue;
		}

		// jointのTransform
		const NodeAnimation& currentNode = currentIt->second;

		if (nextAnimation_) {
			Vector3 currentTranslate = joint.transform.translate;
			Quaternion currentRotate = joint.transform.rotate;
			Vector3 currentScale = joint.transform.scale;

			if (!currentNode.translate.empty()) {
				currentTranslate = CalculateValue(currentNode.translate, animationTime_);
			}
			if (!currentNode.rotate.empty()) {
				currentRotate = Normalize(CalculateValue(currentNode.rotate, animationTime_));
			}
			if (!currentNode.scale.empty()) {
				currentScale = CalculateValue(currentNode.scale, animationTime_);
			}

			// 次値（存在しなければ現在値を維持）
			Vector3 nextTranslate = currentTranslate;
			Quaternion nextRotate = currentRotate;
			Vector3 nextScale = currentScale;

			if (auto nextIt = nextAnimation_->nodeAnimations.find(joint.name);
				nextIt != nextAnimation_->nodeAnimations.end()) {
				const NodeAnimation& nextNode = nextIt->second;
				if (!nextNode.translate.empty()) {
					nextTranslate = CalculateValue(nextNode.translate, nextAnimationTime_);
				}
				if (!nextNode.rotate.empty()) {
					nextRotate = Normalize(CalculateValue(nextNode.rotate, nextAnimationTime_));
				}
				if (!nextNode.scale.empty()) {
					nextScale = CalculateValue(nextNode.scale, nextAnimationTime_);
				}
			}

			// 補間
			joint.transform.translate = Lerp(currentTranslate, nextTranslate, t);
			joint.transform.rotate = Normalize(Slerp(currentRotate, nextRotate, t));
			joint.transform.scale = Lerp(currentScale, nextScale, t);

		} else {
			if (!currentNode.translate.empty()) {
				joint.transform.translate = CalculateValue(currentNode.translate, animationTime_);
			}
			if (!currentNode.rotate.empty()) {
				joint.transform.rotate = Normalize(CalculateValue(currentNode.rotate, animationTime_));
			}
			if (!currentNode.scale.empty()) {
				joint.transform.scale = CalculateValue(currentNode.scale, animationTime_);
			}
		}

		joint.localMatrix = MakeAffineMatrix(
			joint.transform.scale,
			joint.transform.rotate,
			joint.transform.translate);
	}

	if (t >= 1.0f) {
		// 完全に移行
		animation_ = nextAnimation_;
		animationTime_ = nextAnimationTime_;
		nextAnimation_.reset();
	}
}

void AnimationPlayer::ChangeAnimation(std::shared_ptr<Animation> animation, float duration, float startTime, bool restart) {
	// 切替中のものと同じ
	if (nextAnimation_ == animation) {
		if (restart) { nextAnimationTime_ = AdvanceTime(*animation, startTime, 0.0f); }
		return;
	}
	// 再生中のものと同じ(切替中ではない)
	if (animation_ == animation && !nextAnimation_) {
		if (restart) { animationTime_ = AdvanceTime(*animation, startTime, 0.0f); }
		return;
	}

	nextAnimation_ = animation;
	nextAnimationTime_ = AdvanceTime(*animation, startTime, 0.0f);
	blendTime_ = 0;
	blendDuration_ = duration;
}

bool AnimationPlayer::IsAnimationEnded() {
	if (!animation_->isLoop && animationTime_ == animation_->duration) {
		return true;
	}
	return false;
}

Vector3 AnimationPlayer::CalculateValue(const std::vector<KeyframeVector3>& keyframes, float time) {
	assert(!keyframes.empty()); // キーフレームなし
	if (keyframes.size() == 1 || time <= keyframes[0].time) { // キーフレーム一つor最初のキーフレーム前
		return keyframes[0].value;
	}

	for (size_t index = 0; index < keyframes.size() - 1; ++index) {
		size_t nextIndex = index + 1;

		// キーフレーム間に現在時間があれば補間
		if (keyframes[index].time <= time && time <= keyframes[nextIndex].time) {
			float t = (time - keyframes[index].time) / (keyframes[nextIndex].time - keyframes[index].time);
			return Lerp(keyframes[index].value, keyframes[nextIndex].value, t);
		}
	}

	// 最後のキーフレーム
	return (*keyframes.rbegin()).value;
}

Quaternion AnimationPlayer::CalculateValue(const std::vector<KeyframeQuaternion>& keyframes, float time) {
	assert(!keyframes.empty()); // キーフレームなし
	if (keyframes.size() == 1 || time <= keyframes[0].time) { // キーフレーム一つor最初のキーフレーム前
		return keyframes[0].value;
	}

	for (size_t index = 0; index < keyframes.size() - 1; ++index) {
		size_t nextIndex = index + 1;

		// キーフレーム間に現在時間があれば補間
		if (keyframes[index].time <= time && time <= keyframes[nextIndex].time) {
			float t = (time - keyframes[index].time) / (keyframes[nextIndex].time - keyframes[index].time);
			return Slerp(keyframes[index].value, keyframes[nextIndex].value, t);
		}
	}

	// 最後のキーフレーム
	return (*keyframes.rbegin()).value;
}