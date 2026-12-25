#include "StatusIconUI.h"
#include "Objects/Character/Status/Burn/BurnStatus.h"
#include "Objects/Character/Status/Freeze/FreezeStatus.h"
#include <algorithm>
#include <cmath>

StatusIconUI::StatusIconUI() {
	auto& asset = GameContext::GetInstance().Asset();
	for (int i = 0; i < kKindCount; ++i) {
		icons_[i].back = asset.LoadSprite(kStyles[i].texture);
		icons_[i].fill = asset.LoadSprite(kStyles[i].texture);
	}
}

void StatusIconUI::Preload() {
	for (const Style& style : kStyles) {
		GameContext::GetInstance().Asset().LoadTexture(style.texture);
	}
}

void StatusIconUI::Draw(const Vector3& worldPos, float radius, const BurnStatus& burn, const FreezeStatus& freeze) {
	std::array<View, kKindCount> views;
	views[kBurn] = { burn.IsBurning() || burn.HasStack(), burn.IsBurning(),
		burn.IsBurning() ? burn.GetRemainRate() : burn.GetStackRate(), burn.GetIgnitedTime() };
	views[kFreeze] = { freeze.IsFrozen() || freeze.HasStack(), freeze.IsFrozen(),
		freeze.IsFrozen() ? freeze.GetRemainRate() : freeze.GetStackRate(), freeze.GetFrozenTime() };

	const int count = int(std::count_if(views.begin(), views.end(), [](const View& v) { return v.isVisible; }));
	if (count == 0) { return; }

	auto& ctx = GameContext::GetInstance();
	auto camera = ctx.Render().GetCamera();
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
	// キャラクターの上端(画面上の半径ぶん上)の、さらに上に、中央をそろえて並べる
	const float radiusOnScreen = Length(edge - base);
	Vector2 center = { base.x - kIconSpacing * float(count - 1) * 0.5f, base.y - radiusOnScreen - kIconGap - kIconSize * 0.5f };

	for (int i = 0; i < kKindCount; ++i) {
		if (!views[i].isVisible) { continue; }
		DrawIcon(Kind(i), views[i], center);
		center.x += kIconSpacing;
	}
}

void StatusIconUI::DrawIcon(Kind kind, const View& view, const Vector2& center) {
	auto& render = GameContext::GetInstance().Render();
	const Style& style = kStyles[kind];
	Icon& icon = icons_[kind];

	// 大きさ(発動した瞬間は大きく、発動している間は脈打つ)
	float scale = 1.0f;
	Vector4 fillColor = style.stackColor;
	if (view.isActive) {
		const float flash = 1.0f - std::clamp(view.activeTime / kFlashTime, 0.0f, 1.0f);
		scale += kFlashScale * flash * flash;
		scale += style.pulseScale * (0.5f + 0.5f * std::sin(view.activeTime * kPulseSpeed));
		fillColor = style.activeColor;
		// 光った瞬間は白に近づける
		fillColor.x += (1.0f - fillColor.x) * flash;
		fillColor.y += (1.0f - fillColor.y) * flash;
		fillColor.z += (1.0f - fillColor.z) * flash;
	}

	const Vector2 size = { kIconSize * scale, kIconSize * scale };
	const Vector2 leftTop = center - size * 0.5f;

	icon.back->SetPosition(leftTop);
	icon.back->SetSize(size);
	icon.back->SetColor(kBackColor);
	render.DrawSprite(icon.back.get());

	if (view.rate <= 0.0f) { return; }
	// 下から上に増やす。表示の高さと、画像の切り取る高さを同じ割合で縮め、下端をそろえる
	const Vector2 textureSize = icon.fill->GetTextureSize();
	const float emptyRate = 1.0f - view.rate;
	icon.fill->SetPosition({ leftTop.x, leftTop.y + size.y * emptyRate });
	icon.fill->SetSize({ size.x, size.y * view.rate });
	icon.fill->SetTextureRect(0.0f, textureSize.y * emptyRate, textureSize.x, textureSize.y * view.rate);
	icon.fill->SetColor(fillColor);
	render.DrawSprite(icon.fill.get());
}
