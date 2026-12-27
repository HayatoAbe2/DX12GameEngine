#pragma once
#include "GameCommon.h"
#include "WeaponStatus.h"
#include "ShotModifier.h"
#include "Objects/Character/Character.h"
#include "Timer/Timer.h"
#include "Objects/Bullet/Bullet.h"
#include "Objects/Item/Item.h"
#include "Effect/Charge/ChargeEffect.h"

class BulletManager;
class MapCheck;

/// <summary>
/// 武器
/// </summary>
class Weapon : public Item {
public:
	Weapon(const WeaponData& data, std::unique_ptr<Model> model, std::unique_ptr<Model> shadowModel);
	~Weapon() = default;

	// 発射入力されたときの処理
	float Trigger(const Vector3& pos, const Vector2& dir, BulletManager* bulletManager, Character* from);
	void Update(const Vector3& pos, const Vector2& dir, BulletManager* bulletManager, Character* from, bool isPress = false);
	void Draw();

	Model* GetModel() { return model_.get(); }
	Model* GetShadowModel() { return shadowModel_.get(); }

	// ステータス(強化分)
	std::array<ModifierValue, size_t(ModifierStats::count)>& GetModifier() { return data_.modifiers; }

	// 撃つ攻撃の補正(パッシブの分。毎フレーム、持っているキャラが渡す)
	void SetShotModifier(const ShotModifier& modifier) { shotModifier_ = modifier; }

	// データ(基礎数値)
	const WeaponData& GetData() const { return data_; }

	float GetCharge() const { return charge_; }
	bool CanChange() const { return canChange_; }

	// 銃口の位置(補正後の武器の座標。前が +Z。武器の拡大前)
	const Vector3& GetMuzzleLocal() const { return muzzleLocal_; }

	// モデルの補正を変える(エディタのプレビュー用。モデルと銃口に反映する)
	void SetModelOffset(const WeaponModelOffset& offset);

	/// <summary>
	/// モデルのいちばん上のノードに補正を入れる(武器エディタのプレビューでも使う)
	/// </summary>
	/// <returns>補正後のいちばん上のノードの行列(モデルがなければ単位行列)</returns>
	static Matrix4x4 ApplyModelOffsetToModel(Model* model, const WeaponModelOffset& offset);

	/// <summary>
	/// モデルの元の色に、補正の色を掛ける(武器エディタのプレビュー・アイコンでも使う)
	/// </summary>
	static void ApplyModelColor(Model* model, const WeaponModelOffset& offset);

	/// <summary>
	/// 補正後のモデルを囲む箱(武器の座標)。プレビュー・アイコンのカメラ合わせに使う
	/// </summary>
	/// <param name="rootMatrix">ApplyModelOffsetToModelの戻り値</param>
	/// <returns>頂点がなければ false</returns>
	static bool GetModelBounds(Model* model, const Matrix4x4& rootMatrix, Vector3& minPos, Vector3& maxPos);
	// 弾を出す位置を外から決める(プレイヤー用)。銃口の位置で、間に壁があれば壁の手前。
	// blocked: 壁で手前にずらした(弾の半径ぶん前に出さない)。設定しなければ従来どおり pos から計算する
	void SetMuzzle(const Vector3& muzzle, bool blocked) {
		muzzle_ = muzzle;
		isMuzzleBlocked_ = blocked;
		hasMuzzle_ = true;
	}

	// 範囲攻撃を置く位置(ターゲット)を外から決める。ターゲットがいなければ ClearTarget(前方 offset の位置に置く)
	void SetTarget(const Vector2& target) { target_ = target; }
	void ClearTarget() { target_.reset(); }

private:
	// 弾の発射
	float Fire(const Vector3& pos, const Vector2& dir, BulletManager* bulletManager, Character* from);
	// 範囲攻撃の設置(ターゲットがいればその位置、いなければ前方 offset の位置)
	// sideOffset: 狙う向きに対して横にずらす距離(複数置くとき)
	void PlaceArea(const Vector3& pos, const Vector2& dir, BulletManager* bulletManager, Character* from, float damage, float sideOffset);
	// ターゲットがいないときに範囲攻撃を置く位置
	Vector2 ForwardAreaPosition(const Vector3& pos, const Vector2& dir, float offset, Character* from, const MapCheck* mapCheck) const;
	// start から end までの間に壁があれば、壁の手前の位置を返す(なければ end)
	static Vector2 StopBeforeWall(const Vector2& start, const Vector2& end, const MapCheck* mapCheck);
	void SetChargeStartTimer();
	// 溜めエフェクト
	void SpawnChargeEffect();

	WeaponData data_;
	ShotModifier shotModifier_;
	std::unique_ptr<Model> model_;
	std::unique_ptr<Model> shadowModel_;

	Timer reloadStartTimer_;
	float charge_ = 0;

	bool canChange_ = true;

	// モデルの補正を、モデル(と影)のいちばん上のノードに入れる。銃口も求め直す
	void ApplyModelOffset();

	// 銃口
	Vector3 muzzleLocal_ = { 0.0f, 0.0f, 0.5f };
	Vector3 muzzle_{};
	bool isMuzzleBlocked_ = false;
	bool hasMuzzle_ = false;
	// 範囲攻撃を置く位置(XZ)。なければ前方に置く
	std::optional<Vector2> target_;
	// 銃口を外から決めていない(敵など)ときの、弾を出す高さ
	static constexpr float kEnemyMuzzleHeight = 0.5f;
	// ターゲットなしの範囲攻撃を壁で止めるとき、壁からどれだけ手前に置くか
	static constexpr float kAreaWallMargin = 0.1f;
	// 弾の中心(銃口から弾の半径ぶん前。壁で手前にずらしたときはそのまま)
	Vector2 ShootPosition(const Vector3& pos, const Vector2& dir, float bulletRadius) const;

	// チャージショット用パーティクル
	std::unique_ptr<ChargeEffect> chargeEffect_;
	float chargeRatio_ = 1.0f;
};

