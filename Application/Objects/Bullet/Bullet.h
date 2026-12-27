#pragma once
#include "GameCommon.h"
#include "BulletChangeRunner.h"
#include "Objects/Weapon/WeaponStatus.h"
#include <memory>
#include <Timer/Timer.h>
#include "Effect/EffectManager.h"
#include "Objects/DamageArea/DamageAreaManager.h"
#include <Objects/Character/Character.h>

class MapCheck;
class BulletParticles;

// 弾が狙える相手1体分
struct BulletTarget {
	const Character* character = nullptr;
	Vector2 position{};
};

/// <summary>
/// 発射された弾
/// </summary>
class Bullet {
public:
	Bullet(const Vector2& pos, const Vector2& direction, const BulletData& data, Character* from);
	~Bullet() = default;
	// playerPosition: 敵の弾が、途中で狙い直すときの相手の位置
	// enemies: 追尾するプレイヤーの弾が狙う敵
	// splitBullets: 分裂したときに、分かれた弾を足す先
	void Update(MapCheck* mapCheck, EffectManager* effectManager, DamageAreaManager* damageAreaManager,
		const Vector2& playerPosition, const std::vector<BulletTarget>& enemies, std::vector<std::unique_ptr<Bullet>>& splitBullets);
	// 光の粒を出す先を受け取り、発射したときの光を出す(BulletManager に追加されたときに呼ばれる)
	void OnAdded(BulletParticles* particles);
	// 弾本体(中心が明るく外側がぼやける光の玉 + 尾)の粒を出す。描画の前に毎フレーム呼ぶ
	void EmitBody();
	void Hit();
	// 相手の弾の効果で消される
	void Erase();

	const Team GetTeam() const { return team_; }
	const Circle& GetCollider() const { return collider_; }
	BulletData& GetData() { return data_; }
	float GetDamage() const { return data_.damage; }
	float GetKnockback() const { return data_.knockback; }
	bool IsDead() const { return isDead_; }
	bool IsBeam() const { return data_.traits.move.beam.has_value(); }
	// 当たった場所(光線は、当たった相手にいちばん近い光線の上。それ以外は弾の中心)
	Vector2 GetHitPosition(const Vector2& targetCenter) const;
	Vector2 GetPrePos() const { return prePos_; }
	// この敵に当たれるか(貫通弾は、同じ敵には間隔を空けないと当たらない)
	bool CanHit(const Character* target) const;
	// 当たった敵を記録する(貫通弾の、同じ敵への連続ヒットの間隔用)
	void RecordHit(const Character* target);

	void OnHitWall(EffectManager* effectManager, DamageAreaManager* damageAreaManager);
	void OnHitAnything(EffectManager* effectManager, DamageAreaManager* damageAreaManager);
private:
	// 分裂するとき、元の弾の状態を引き継ぐためのコピー(撃ったキャラが先に消えていてもよい)
	Bullet(const Bullet&) = default;

	// 途中変化を進める。分裂して消えたら true
	bool UpdateChanges(const Vector2& playerPosition, std::vector<std::unique_ptr<Bullet>>& splitBullets);
	// 分裂する(自分は消える)
	void Split(const SplitChange& split, std::vector<std::unique_ptr<Bullet>>& splitBullets);
	// 移動の処理
	void Move(MapCheck* mapCheck, EffectManager* effectManager, DamageAreaManager* damageAreaManager);
	// 追尾: 近くの相手の方へ、進む向きを曲げる
	void UpdateHoming(const MapCheck* mapCheck, const Vector2& playerPosition, const std::vector<BulletTarget>& enemies);
	// 光線の始まりと終わりを決める(プレイヤーが撃った光線は、動いても銃口から出続ける)
	void UpdateBeam(const MapCheck* mapCheck);
	// 相手を突き抜け、同じ相手には決まった回数しか当たらない弾か
	bool PassesThrough() const { return data_.traits.move.boomerang || IsBeam(); }
	// ブーメランの移動(行きは遅くなって止まり、帰りは撃った人へ戻る)
	void MoveBoomerang(MapCheck* mapCheck);
	// ブーメランが戻る先(プレイヤーは今いる位置。敵は先に消えることがあるので撃った位置)
	Vector2 BoomerangReturnTarget() const;

	// ---- 見た目 ----
	// 光線
	void EmitBeam();
	// 引き寄せの、中心へ吸い込まれる粒
	void EmitPull();
	// 当たったときの飛び散り(power: 勢いの倍率)
	void EmitSplash(int count, float power);
	// 寿命で消えたときのふわっと消える光
	void EmitVanish();
	// 発射したときの光
	void EmitMuzzleFlash();
	// 描画する高さ
	float DrawHeight() const;
	// 動いている向き(XZ)。動いていなければ発射方向
	Vector2 MoveDirection() const;

	// 弾ステータス
	BulletData data_;

	// 衝突判定
	Circle collider_;

	// 前フレーム座標
	Vector2 prePos_{};
	// 速度
	Vector2 velocity_{};
	// 生存時間
	int lifeTime_ = 0;
	// 途中変化
	BulletChangeRunner changeRunner_;

	// 死亡フラグ(判定をやめて、次の更新で弾リストから消える)
	bool isDead_ = false;

	// 当たった敵と、次に当たれるまでの残り時間(秒)。時間が来たら消す
	// (消えた敵のアドレスは比べるだけで、中身には触らない)
	struct HitRecord {
		const Character* target = nullptr;
		float remaining = 0.0f;
	};
	std::vector<HitRecord> hitRecords_;

	// 撃った位置(ブーメランが敵の弾のときに戻る先、光線の始まり)と、そのときの撃ったキャラの位置
	Vector2 launchPos_{};
	Vector2 launchUserPos_{};
	// ブーメランが戻ってきたとみなす距離(戻る先の中心から。弾の半径に足す)
	static constexpr float kBoomerangCatchRange = 0.6f;

	// 射撃者
	Character* user_ = nullptr;
	// 撃ったキャラの陣営(撃ったキャラが先に消えても使えるよう、作ったときに覚える)
	Team team_ = Team::Enemy;

	// ---- パーティクル ----
	// 粒を出す先(全部の弾で共有。持ち主は BulletManager)
	BulletParticles* particles_ = nullptr;

	// 弾本体と尾
	// 粒の画像は端の半分がぼやけているので、半径の4倍で明るい部分がちょうど当たり判定の大きさになる
	static constexpr float kGlowScale = 6.5f;		// 外側のぼんやりした光(半径に対する大きさ)
	static constexpr float kCoreScale = 4.0f;		// 中心の明るい玉(=当たり判定の大きさ)
	static constexpr float kCoreWhiteness = 0.65f;	// 中心をどれだけ白に寄せるか
	static constexpr float kTrailScale = 3.2f;		// 尾の大きさ
	static constexpr int kTrailLifeTime = 10;		// 尾が残るフレーム数
	static constexpr int kMaxTrailPerFrame = 4;		// 1フレームに出す尾の最大数
	static constexpr float kMinTrailMove = 0.05f;	// これより動いていなければ尾を出さない(半径に対する割合。止まった弾に重なって明るくなるため)
	Vector3 trailPrev_{};		// 前回尾を出した位置
	bool hasTrailPrev_ = false;

	// 光線(粒を並べて線にする。重なって明るくなるので、1つずつは薄くする)
	static constexpr float kBeamInterval = 0.8f;	// 粒の間隔(半径に対する割合)
	static constexpr float kBeamGlowAlpha = 0.15f;	// 外側の光の濃さ
	static constexpr float kBeamCoreAlpha = 0.45f;	// 中心の濃さ
	static constexpr float kBeamEndScale = 9.0f;	// 終わりの光の大きさ(半径に対する倍率)

	// 引き寄せの粒
	static constexpr int kPullParticlePerFrame = 4;		// 1フレームに出す数
	static constexpr int kPullParticleLifeTime = 24;	// 中心に着くまでのフレーム数
	static constexpr float kPullParticleSize = 0.3f;	// 大きさ
	static constexpr float kPullSwirl = 0.6f;			// 横へ流れる速さ(中心へ向かう速さに対する割合)

	// 飛び散り
	static constexpr int kSplashCount = 12;			// 1回のヒットで飛び散る数
	static constexpr int kSplashMaxLifeTime = 24;	// 飛び散りが残る最大フレーム数
	static constexpr float kGravity = 18.0f;		// 飛び散りにかかる重力(単位/秒^2)
};

