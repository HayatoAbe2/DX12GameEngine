#pragma once
#include "GameCommon.h"
#include "Effect/Hit/HitEffect.h"
#include "Effect/Explode/ExplodeEffect.h"
#include "Effect/Death/DeathEffect.h"
#include "Effect/ParticleBurst/ParticleBurst.h"
#include "Effect/Appear/AppearEffect.h"
#include "Effect/Ambient/AmbientParticles.h"
#include "Effect/HitStop/HitStop.h"

class Camera;

/// <summary>
/// 敵や弾が消えたあとで続くエフェクト/パーティクルの管理
/// </summary>
class EffectManager {
public:
	void Initialize();
	void Update();
	void Draw(Camera*camera);

	void SpawnHitEffect(const Vector3& pos);
	// radius: 爆発の範囲(ダメージの半径)。見た目の大きさをこれに合わせる
	void SpawnExplodeEffect(const Vector3 pos, float radius);
	void SpawnChargeEffect(const Vector3 pos, const float radius);
	// 敵の撃破(pos: 足元 radius: 敵の半径)
	void SpawnDeathEffect(const Vector3& pos, float radius);
	// 敵の出現(pos: 足元 radius: 敵の半径 duration: 出現にかかる時間(秒))
	void SpawnAppearEffect(const Vector3& pos, float radius, float duration);
	// アイテムを拾った(pos: アイテムの位置)
	void SpawnPickupEffect(const Vector3& pos, const Vector4& color);
	// 戦闘バリアの出現・消滅(positions: バリアの各タイルの位置)
	void SpawnBarrierEffect(const std::vector<Vector3>& positions, bool isAppear);
	// 漂う光の粒を出す範囲の中心(毎フレーム、プレイヤーの位置を渡す)
	void SetAmbientCenter(const Vector3& center) { ambientCenter_ = center; }

	// ---- 色 ----
	static constexpr Vector4 kAppearColor = { 0.75f, 0.35f, 1.0f, 1.0f };	// 敵の出現(紫)
	static constexpr Vector4 kExplodeColor = { 1.0f, 0.55f, 0.15f, 1.0f };	// 爆発(橙)
	static constexpr Vector4 kBarrierColor = { 0.3f, 0.5f, 1.0f, 1.0f };	// バリア(青)
	static constexpr Vector4 kMoneyColor = { 1.0f, 0.85f, 0.3f, 1.0f };		// お金(金)
	static constexpr Vector4 kHealColor = { 1.0f, 0.4f, 0.55f, 1.0f };		// 回復アイテム(桃)
private:
	// 爆発の火花と衝撃の輪
	// scale: 基準(半径 kExplodeBaseRadius)に対する大きさ
	void SpawnExplodeBurst(const Vector3& pos, float scale);
	static constexpr float kExplodeBaseRadius = 3.0f; // 演出の数値を決めたときの爆発の半径

	std::vector<std::unique_ptr<ParticleBurst>> bursts_;
	std::vector<std::unique_ptr<AppearEffect>> appear_;
	std::unique_ptr<AmbientParticles> ambient_;
	Vector3 ambientCenter_{};

	std::vector<std::unique_ptr<DeathEffect>> death_;
	const Vector4 kDeathColor = { 0.75f, 0.35f, 1.0f, 1.0f };	// 撃破エフェクトの色(紫)
	std::vector<std::unique_ptr<Model>> hitEffect_;
	std::vector<std::unique_ptr<HitEffect>> hitSpark_;
	std::vector<std::unique_ptr<ExplodeEffect>> explode_;

	// ---- 使い回し用(終わったエフェクトをここに戻し、次の生成で再利用する) ----
	// 被弾や爆発のたびにモデル(GPUバッファ)を作らないようにする
	std::vector<std::unique_ptr<Model>> hitEffectPool_;
	std::vector<std::unique_ptr<HitEffect>> hitSparkPool_;
	std::vector<std::unique_ptr<ExplodeEffect>> explodePool_;
	MaterialData hitEffectBaseMaterial_{}; // hitEffect.obj の読み込み直後のマテリアル(再利用時に戻す)
	bool hasHitEffectBaseMaterial_ = false;
	static constexpr int kHitPrewarmCount = 8;		// 最初に用意しておくヒットエフェクトの数
	static constexpr int kExplodePrewarmCount = 2;	// 最初に用意しておく爆発の数
	std::unique_ptr<Model> CreateHitEffectModel();
	float hitEffectUpScaleSpeed_ = 0.2f;

	
};

