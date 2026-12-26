#pragma once
#include "GameCommon.h"
#include "Objects/Attack/AttackData.h"
#include "Objects/Attack/AttackRunner.h"
#include <functional>
#include <memory>

class BulletManager;

/// <summary>
/// 攻撃の試し撃ち(攻撃エディタ用)。敵を出さずに、決まった位置からプレイヤーへ攻撃する
/// </summary>
class AttackTester {
public:
	struct Settings {
		bool isRepeat = true;	// くり返す(間隔は攻撃の waitTime)
		bool noDamage = true;	// ダメージを受けない(弾は当たる)
		float distance = 5.0f;	// プレイヤーから撃つ位置までの距離(画面の奥側)
	};

	AttackTester();
	~AttackTester();

	// 撃つ攻撃をもらう関数。撃ち始めるたびに呼ぶので、くり返す間も編集中の内容になる(nullptr なら撃てるようになるまで待つ)
	void SetSource(std::function<std::shared_ptr<const AttackData>()> source) { source_ = std::move(source); }

	// 今のプレイヤーの位置から、撃つ位置を決めて始める(次の更新から)
	void Start() { isStartRequested_ = true; }
	// 撃つのをやめる(出ている弾はそのまま)
	void Stop();
	bool IsActive() const { return isActive_ || isStartRequested_; }

	void Update(float deltaTime, const Vector2& target, BulletManager* bulletManager);
	// 撃つ位置の輪
	void DrawTransparent();

	Settings& GetSettings() { return settings_; }

private:
	class Shooter;

	// 次の攻撃を始める。撃てる攻撃がなければ false
	bool StartAttack(const Vector2& target);

	std::function<std::shared_ptr<const AttackData>()> source_;
	Settings settings_;
	std::unique_ptr<Shooter> shooter_;	// 弾が撃ったキャラを覚えているので、止めても残しておく
	AttackRunner runner_;
	bool isStartRequested_ = false;
	bool isActive_ = false;
	float waitTimer_ = 0.0f;			// 次の攻撃までの残り時間(秒)

	static constexpr float kMinWaitTime = 0.1f;	// くり返す間隔の下限(秒)
};
