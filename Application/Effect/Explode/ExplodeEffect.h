#pragma once
#include "GameCommon.h"
#include "Timer/Timer.h"

/// <summary>
/// 爆発エフェクト
/// </summary>
class ExplodeEffect final {
public:
	// モデルの読み込みだけ行う(使い回し用。Start を呼ぶまで再生しない)
	ExplodeEffect();
	ExplodeEffect(const Vector3 pos, const Vector4 color, const float maxSize);
	// 最初から再生し直す
	void Start(const Vector3 pos, const Vector4 color, const float maxSize);
	void Update();
	void Draw(Camera* camera);

	bool IsFinished() {
		return timer_.GetState() == TimerState::Finished;
	}
	std::unique_ptr<Model> dome_;
	float size_ = 0;
	float maxSize_ = 5.0f;

	Timer timer_;
	const float duration_ = 0.5f;
	float alphaStart_ = 0.5f;
};
