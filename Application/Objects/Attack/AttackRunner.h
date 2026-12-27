#pragma once
#include "GameCommon.h"
#include "Objects/Attack/AttackData.h"
#include <functional>
#include <memory>
#include <vector>

class BulletManager;
class Character;

// 攻撃を進めるときに渡す、その時点の状況
struct AttackContext {
	Character* user = nullptr;	// 撃つキャラ
	Vector2 target{};			// 狙う相手の位置(XZ)
	BulletManager* bulletManager = nullptr;
	std::function<bool(const SummonShape&)> summon;	// 敵を召喚する(1体でも出せたら true。無ければ召喚しない)
};

/// <summary>
/// 攻撃を1つ実行する。攻撃の中の発射を、それぞれの開始時刻・間隔で重ねて撃つ
/// Update を呼ばない間(凍結・スタン中など)は時間が止まり、続きから再開する
/// </summary>
class AttackRunner {
public:
	// damageRate: ダメージの倍率(難易度用)
	void Start(std::shared_ptr<const AttackData> attack, const Vector2& lockedDirection, const Vector2& lockedTarget, float damageRate);
	void Stop() { attack_.reset(); }
	void Update(float deltaTime, const AttackContext& context);

	// すべての発射が終わるまで true
	bool IsRunning() const { return attack_ != nullptr; }
	const AttackData* GetAttack() const { return attack_.get(); }

private:
	// 発射1回分。index: 何回目か(0から)
	void Fire(const AttackShot& shot, int index, const AttackContext& context) const;

	// 形ごとの出し方。direction: 狙った向き(ラジアン)
	void Emit(const RingShape& shape, const BulletData& bullet, float direction, const Vector2& target, const AttackContext& context) const;
	void Emit(const FanShape& shape, const BulletData& bullet, float direction, const Vector2& target, const AttackContext& context) const;
	void Emit(const ScatterShape& shape, const BulletData& bullet, float direction, const Vector2& target, const AttackContext& context) const;
	void Emit(const AreaShape& shape, const BulletData& bullet, float direction, const Vector2& target, const AttackContext& context) const;
	void Emit(const SummonShape& shape, const BulletData& bullet, float direction, const Vector2& target, const AttackContext& context) const;

	// 弾を1発撃つ
	void AddBullet(const BulletData& bullet, float direction, const AttackContext& context) const;

	std::shared_ptr<const AttackData> attack_;
	std::vector<int> firedCounts_;	// 発射ごとの、撃った回数
	float time_ = 0.0f;				// 攻撃が始まってからの時間(秒)
	float damageRate_ = 1.0f;

	// 攻撃を始めたときの向き・相手の位置(ShotAim::Locked 用)
	Vector2 lockedDirection_{};
	Vector2 lockedTarget_{};

	static constexpr float kMuzzleDistance = 1.0f;	// 撃つキャラの中心から弾の後ろ端までの距離
	static constexpr float kMuzzleHeight = 0.5f;	// 弓なりの弾を出す高さ
	static constexpr float kMinBulletSpeed = 0.1f;	// 弾速の変化で止まらないための下限
};
