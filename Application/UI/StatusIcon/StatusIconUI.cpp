#include "StatusIconUI.h"
#include "Objects/Character/Status/BurnStatus.h"
#include <algorithm>
#include <cmath>

StatusIconUI::StatusIconUI() {
	auto& asset = GameContext::GetInstance().Asset();
	back_ = asset.LoadSprite(kFireTexture);
	fill_ = asset.LoadSprite(kFireTexture);
}

void StatusIconUI::Preload() {
	GameContext::GetInstance().Asset().LoadTexture(kFireTexture);
}

void StatusIconUI::Draw(const Vector3& worldPos, float radius, const BurnStatus& burn) {
	const bool isBurning = burn.IsBurning();
	if (!isBurning && !burn.HasBuildup()) { return; }

	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();
	auto camera = render.GetCamera();
	const Matrix4x4 viewProjection = camera->viewMatrix_ * camera->projectionMatrix_;

	// 画面座標(見えないなら出さない)
	auto toUI = [&](const Vector3& p, Vector2& out) {
		const Vector4 clip = TransformVector(Vector4(p.x, p.y, p.z, 1.0f), viewProjection);
		if (clip.w <= 0.0f) { return false; }
		out = ctx.NdcToUI({ clip.x / clip.w, clip.y / clip.w });
		return true;
	};
	Vector2 base;
	Vector2 edge;
	if (!toUI(worldPos, base) || !toUI(worldPos + Vector3{ 0.0f, 0.0f, radius }, edge)) { return; }
	// キャラクターの上端(画面上の半径ぶん上)の、さらに上に出す
	const float radiusOnScreen = Length(edge - base);
	const Vector2 center = { base.x, base.y - radiusOnScreen - kIconGap - kIconSize * 0.5f };

	// 大きさ(発動した瞬間は大きく、燃えている間は脈打つ)
	float scale = 1.0f;
	float rate = burn.GetBuildupRate();
	Vector4 fillColor = kBuildupColor;
	if (isBurning) {
		const float t = burn.GetIgnitedTime();
		const float flash = 1.0f - std::clamp(t / kIgniteFlashTime, 0.0f, 1.0f);
		scale += kIgniteFlashScale * flash * flash;
		scale += kPulseScale * (0.5f + 0.5f * std::sin(t * kPulseSpeed));
		rate = burn.GetRemainRate();
		fillColor = kBurningColor;
		// 光った瞬間は白に近づける
		fillColor.y += (1.0f - fillColor.y) * flash;
		fillColor.z += (1.0f - fillColor.z) * flash;
	}

	const Vector2 size = { kIconSize * scale, kIconSize * scale };
	const Vector2 leftTop = center - size * 0.5f;

	back_->SetPosition(leftTop);
	back_->SetSize(size);
	back_->SetColor(kBackColor);
	render.DrawSprite(back_.get());

	if (rate <= 0.0f) { return; }
	// 下から上に増やす。表示の高さと、画像の切り取る高さを同じ割合で縮め、下端をそろえる
	const Vector2 textureSize = fill_->GetTextureSize();
	const float emptyRate = 1.0f - rate;
	fill_->SetPosition({ leftTop.x, leftTop.y + size.y * emptyRate });
	fill_->SetSize({ size.x, size.y * rate });
	fill_->SetTextureRect(0.0f, textureSize.y * emptyRate, textureSize.x, textureSize.y * rate);
	fill_->SetColor(fillColor);
	render.DrawSprite(fill_.get());
}
