#include "DamagePopupUI.h"
#include <algorithm>
#include <cmath>
#include <format>

std::vector<DamagePopupUI::Popup>& DamagePopupUI::Popups() {
	static std::vector<Popup> popups;
	return popups;
}

std::string DamagePopupUI::FormatDamage(float damage) {
	// 小数第1位まで。整数なら小数点を付けない
	float rounded = std::round(damage * 10.0f) / 10.0f;
	if (std::fabs(rounded - std::round(rounded)) < 0.001f) {
		return std::format("{}", int(std::round(rounded)));
	}
	return std::format("{:.1f}", rounded);
}

void DamagePopupUI::Spawn(const Vector3& worldPos, float damage, Kind kind) {
	if (damage <= 0.0f) { return; }

	auto& popups = Popups();
	// 多すぎるときは古いものから消す
	if (popups.size() >= kMaxPopups) {
		popups.erase(popups.begin());
	}

	auto& ctx = GameContext::GetInstance();
	Popup popup;
	popup.worldPos = worldPos + Vector3{ 0.0f, kHeightOffset, 0.0f };
	popup.text = FormatDamage(damage);
	popup.kind = kind;
	popup.driftX = ctx.RandomFloat(-kMaxDrift, kMaxDrift);
	popups.push_back(popup);
}

void DamagePopupUI::Clear() {
	Popups().clear();
}

void DamagePopupUI::Update() {
	float dt = GameContext::GetInstance().GetDeltatime();
	auto& popups = Popups();
	for (auto& popup : popups) {
		popup.timer += dt;
	}
	std::erase_if(popups, [](const Popup& p) { return p.timer >= kLifeTime; });
}

void DamagePopupUI::Draw() {
	auto& popups = Popups();
	if (popups.empty()) { return; }

	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();
	auto camera = render.GetCamera();
	const Matrix4x4 viewProjection = camera->viewMatrix_ * camera->projectionMatrix_;
	const Vector2 window = ctx.GetRenderWindowSize();

	for (auto& popup : popups) {
		// 画面座標
		Vector4 clipPos = TransformVector(Vector4(popup.worldPos.x, popup.worldPos.y, popup.worldPos.z, 1.0f), viewProjection);
		if (clipPos.w <= 0.0f) { continue; }
		Vector2 pos = {
			(clipPos.x / clipPos.w + 1.0f) * 0.5f * window.x,
			(1.0f - clipPos.y / clipPos.w) * 0.5f * window.y
		};

		// 飛び上がって少し落ちる
		float t = popup.timer;
		pos.y -= kJumpSpeed * t - 0.5f * kGravity * t * t;
		pos.x += popup.driftX * t;

		// 出た瞬間は大きく、すぐ元の大きさに
		float pop = 1.0f - std::clamp(t / kPopTime, 0.0f, 1.0f);
		float scale = 1.0f + kPopScale * pop * pop;

		// 最後に消えていく
		float alpha = std::clamp((kLifeTime - t) / kFadeTime, 0.0f, 1.0f);

		TextStyle style;
		bool isTaken = popup.kind == Kind::Taken;
		style.size = (isTaken ? kTakenFontSize : kDealtFontSize) * scale;
		style.color = isTaken ? Vector4{ 1.0f, 0.2f, 0.2f, alpha } : Vector4{ 1.0f, 1.0f, 1.0f, alpha };
		style.outlineWidth = 3.0f;
		style.outlineColor = { 0.0f, 0.0f, 0.0f, alpha };

		// 中央ぞろえ
		Vector2 size = render.MeasureString(popup.text, style);
		render.DrawString(popup.text, pos - size * 0.5f, style);
	}
}
