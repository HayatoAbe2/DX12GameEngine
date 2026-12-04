#pragma once
#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include "Engine/Asset/Resource/Animation.h"
#include "Objects/Character/Enemy/EnemyData.h"
#include "Timer/Timer.h"

/// <summary>
/// 敵のアニメーション再生の管理
/// </summary>
class EnemyAnimator {
public:
	using Animations = std::array<std::shared_ptr<Animation>, static_cast<int>(EnemyAnimations::Count)>;

	// 再生処理(startTime: 再生を始めるアニメーション内の時間(秒))
	using ApplyFunc = std::function<void(const std::shared_ptr<Animation>&, bool blend, float startTime)>;

	// attackFireTime: 攻撃アニメーションの、弾が出る瞬間に合わせる時間(アニメーション内の秒。負なら合わせない)
	void Initialize(const Animations& animations, ApplyFunc apply, float attackFireTime = -1.0f) {
		animations_ = animations;
		attackFireTime_ = attackFireTime;
		apply_ = std::move(apply);
		current_ = EnemyAnimations::Idle;
		timer_.Reset();
		isDying_ = false;
	}

	// 再生する。設定されていないアニメーションは何もしない
	// startTime: 再生を始めるアニメーション内の時間(秒。元の長さ基準)
	void Play(EnemyAnimations type, float startTime = 0.0f) {
		const std::shared_ptr<Animation>& animation = animations_[static_cast<int>(type)];
		if (!animation || !apply_ || isDying_) { return; }

		startTime = std::clamp(startTime, 0.0f, animation->duration);

		// 通常アニメーションがあるときだけ滑らかにつなぐ
		apply_(animation, animations_[static_cast<int>(EnemyAnimations::Idle)] != nullptr, startTime);
		current_ = type;

		if (type == EnemyAnimations::Idle) {
			timer_.Reset();
			return;
		}

		// 速度を変えたあとの、残りの再生時間だけ待つ
		const float remaining = (animation->speed > 0.0f) ? (animation->duration - startTime) / animation->speed : animation->GetPlayDuration();
		timer_.Start((std::max)(remaining, kMinPlayTime));
		if (type == EnemyAnimations::Dead) { isDying_ = true; }
	}

	// 弾に合わせる攻撃アニメーションがあるか
	bool HasAttackFireTime() const {
		return attackFireTime_ >= 0.0f && animations_[static_cast<int>(EnemyAnimations::Attack)] != nullptr;
	}

	// 弾が出る何秒前から攻撃アニメーションを再生すればよいか(実際の秒数。再生速度込み)
	float GetAttackLeadTime() const {
		if (!HasAttackFireTime()) { return 0.0f; }
		const auto& animation = animations_[static_cast<int>(EnemyAnimations::Attack)];
		const float fireTime = (std::min)(attackFireTime_, animation->duration);
		return animation->speed > 0.0f ? fireTime / animation->speed : fireTime;
	}

	// 攻撃アニメーションを、timeUntilFire 秒後に「弾が出るタイミング」が来るように再生する
	// (間に合わないときは途中から再生して合わせる)
	void PlayAttack(float timeUntilFire) {
		const auto& animation = animations_[static_cast<int>(EnemyAnimations::Attack)];
		if (!animation) { return; }
		if (!HasAttackFireTime()) {
			Play(EnemyAnimations::Attack);
			return;
		}
		const float fireTime = (std::min)(attackFireTime_, animation->duration);
		const float startTime = fireTime - (std::max)(timeUntilFire, 0.0f) * animation->speed;
		Play(EnemyAnimations::Attack, (std::max)(startTime, 0.0f));
	}

	// 毎フレーム呼ぶ
	void Update() {
		if (timer_.GetState() != TimerState::Running) { return; }
		timer_.Update();
		if (timer_.GetState() != TimerState::Finished) { return; }
		timer_.Reset();

		if (current_ == EnemyAnimations::Dead) {
			isDying_ = false;   // 死亡アニメーションが終わった(最後のポーズのまま)
		} else {
			Play(EnemyAnimations::Idle);   // 攻撃・被弾が終わったら通常へ
		}
	}

	// 死亡アニメーションの再生中
	bool IsDying() const { return isDying_; }

	EnemyAnimations GetCurrent() const { return current_; }
	bool Has(EnemyAnimations type) const { return animations_[static_cast<int>(type)] != nullptr; }

private:
	Animations animations_{};
	ApplyFunc apply_;
	float attackFireTime_ = -1.0f;
	EnemyAnimations current_ = EnemyAnimations::Idle;
	Timer timer_;
	bool isDying_ = false;
	static constexpr float kMinPlayTime = 0.01f; // 再生時間の最小(0秒で終わらないように)
};
