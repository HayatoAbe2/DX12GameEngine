#pragma once
#include "GameCommon.h"
#include "Timer/Timer.h"
#include "StackTuning.h"
#include "StatusStack.h"
#include "StatusModifier.h"
#include "Burn/BurnStatus.h"
#include "Freeze/FreezeStatus.h"
#include "UI/StatusIcon/StatusIconUI.h"
#include <memory>


/// <summary>
/// キャラクター1体分の状態異常(炎上・凍結・減速)と、その見た目
/// Character が1つ持ち、プレイヤーにも敵にも同じように働く。調整値は BurnTuning・FreezeTuning・SlowTuning
/// </summary>
class StatusEffects {
public:
	// 溜める(modifier: 攻撃した側の補正)。このとき凍ったら true
	bool Add(const StatusStack& stack, const StatusModifier& modifier, StatusTarget target);
	// 減速させる(蓄積なし。当たるたびに時間を測り直す)
	void AddSlow();

	// 時間を進める。燃えるダメージを与えるタイミングなら、そのダメージを返す(なければ0)
	float Update(const Vector3& position, float radius);
	// 残っている炎の粒を動かす(状態異常が消えたあとも、粒が消えるまで毎フレーム呼ぶ)
	void UpdateParticle();
	// すべて消す
	void Clear();

	// 凍っているか(動けず、攻撃もできない)
	bool IsFrozen() const { return freeze_.IsFrozen(); }
	// 燃えているか
	bool IsBurning() const { return burn_.IsBurning(); }
	// 移動の速さの倍率(減速と凍結を合わせたもの)
	float GetMoveSpeedRate() const;

	// 凍結に合わせて体の色を変える(baseColor: 元の色。nullptr ならモデルの初期の色)
	void ApplyTint(Model& model, const Vector4* baseColor = nullptr);
	// 燃えている間の炎の粒(透明なものの描画で呼ぶ)
	void DrawParticle();
	// 頭上のアイコン(UIの描画で呼ぶ)
	void DrawIcon(const Vector3& position, float radius);

private:
	void AddBurn(float amount, const BurnModifier& modifier, StatusTarget target);
	bool AddFreeze(float amount, const StatusModifier& modifier, StatusTarget target);
	void EmitBurnParticle(const Vector3& position, float radius, float dt);

	BurnStatus burn_;
	FreezeStatus freeze_;
	Timer slowTimer_;

	// ---- 見た目 ----
	StatusIconUI icon_;
	bool isTinted_ = false;		// 体の色を変えているか(元に戻すため)
	std::unique_ptr<ParticleSystem> burnParticle_;	// 炎の粒(初めて燃えたときに作る)
	float burnEmitTimer_ = 0.0f;
};
