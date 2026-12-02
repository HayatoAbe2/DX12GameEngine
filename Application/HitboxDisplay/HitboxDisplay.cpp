#include "HitboxDisplay.h"

HitboxDisplay::HitboxDisplay(Team team) {
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();
	primitive_ = asset.CreatePrimitive(asset.CreateMaterial(asset.LoadTexture("Resources/Debug/gradationLine.png")), PrimitiveShape::Ring);
	primitive_->transform_.rotate.x = std::numbers::pi_v<float> / 2.0f;

	MaterialData data = primitive_->GetMaterial()->GetData();
	data.enableLighting = false;
	switch(team) {
	case Team::Player:
		data.color = { 0.4f, 0.8f, 1.0f, 1.0f };	// 水色
		break;

	case Team::Enemy:
		data.color = { 1.0f, 0.35f, 0.35f, 0.6f };	// 薄い赤
	}
	baseColor_ = data.color;
	primitive_->GetMaterial()->SetData(data);
}

void HitboxDisplay::SetAlpha(float alpha) {
	MaterialData data = primitive_->GetMaterial()->GetData();
	data.color = { baseColor_.x, baseColor_.y, baseColor_.z, baseColor_.w * alpha };
	primitive_->GetMaterial()->SetData(data);
}

void HitboxDisplay::Update(float radius, Vector2 pos) {
	primitive_->transform_.scale = { radius, radius, 1.0f };
	primitive_->transform_.translate = { pos.x, kHeight, pos.y };
}

void HitboxDisplay::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();
	render.DrawPrimitive(primitive_.get());
}
