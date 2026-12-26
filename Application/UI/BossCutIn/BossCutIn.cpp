#include "BossCutIn.h"
#include "BossCutInTuning.h"
#include "Engine/Graphics/GPUResource/RenderTexture/RenderTexture.h"
#include "Sound/SePlayer.h"
#include "UI/Icons/MenuInput.h"
#include "UI/UIStyle.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	constexpr const char* kWhiteTexture = "Resources/Debug/white1x1.png";
	constexpr const wchar_t* kStartSe = L"Resources/Sounds/SE/explosion.mp3";	// 仮の音
	constexpr float kStartSeVolume = 0.8f;
	constexpr float kStartSeSpeed = 0.6f;	// 低く重い音にする

	const Vector4 kClearColor = { 0.0f, 0.0f, 0.0f, 0.0f };	// 絵の背景(透明)
	constexpr float kNearClip = 0.05f;
	constexpr float kFarClip = 200.0f;
	constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;
	constexpr float kLightDown = 0.7f;	// 光を上から当てる度合い

	// 最初は速く、終わりはゆっくり
	float EaseOut(float t) {
		const float remain = 1.0f - t;
		return 1.0f - remain * remain * remain;
	}
	// 最初はゆっくり、終わりは速く
	float EaseIn(float t) { return t * t * t; }

	Vector4 WithAlpha(const Vector4& color, float alpha) { return { color.x, color.y, color.z, color.w * alpha }; }
}

BossCutIn::BossCutIn() {
	auto& asset = GameContext::GetInstance().Asset();
	for (auto* sprite : { &dim_, &band_, &lineTop_, &lineBottom_, &picture_, &pictureShadow_, &flash_ }) {
		*sprite = asset.LoadSprite(kWhiteTexture);
		(*sprite)->SetPivot({ 0.5f, 0.5f });
	}
	for (Sprite* sprite : { band_.get(), lineTop_.get(), lineBottom_.get() }) { sprite->SetRotation(kBandAngle); }
	camera_ = std::make_unique<Camera>();
}

BossCutIn::~BossCutIn() = default;

void BossCutIn::Start(Content content) {
	content_ = std::move(content);
	hasPicture_ = false;
	totalTime_ = 0.0f;
	ChangePhase(Phase::In);
	SePlayer::Play(kStartSe, kStartSeVolume, kStartSeSpeed);
}

void BossCutIn::Stop() {
	ChangePhase(Phase::None);
}

void BossCutIn::ChangePhase(Phase phase) {
	phase_ = phase;
	phaseTime_ = 0.0f;
}

float BossCutIn::GetPhaseRate() const {
	float time = 0.0f;
	switch (phase_) {
	case Phase::In:   time = kInTime; break;
	case Phase::Hold: time = BossCutInTuning::Get().holdTime; break;
	case Phase::Out:  time = kOutTime; break;
	default: break;
	}
	return time > 0.0f ? std::clamp(phaseTime_ / time, 0.0f, 1.0f) : 1.0f;
}

void BossCutIn::Update(float deltaTime) {
	if (!IsActive()) { return; }
	deltaTime = (std::min)(deltaTime, kMaxDeltaTime);
	phaseTime_ += deltaTime;
	totalTime_ += deltaTime;

	// 飛ばす(すぐに消え始める)
	const bool skip = MenuInput::Confirm() || MenuInput::Cancel() || MenuInput::Click();
	if (skip && phase_ != Phase::Out && totalTime_ >= kSkipLockTime) {
		ChangePhase(Phase::Out);
		return;
	}

	if (GetPhaseRate() < 1.0f) { return; }
	switch (phase_) {
	case Phase::In:   ChangePhase(Phase::Hold); break;
	case Phase::Hold: ChangePhase(Phase::Out); break;
	default:          ChangePhase(Phase::None); break;
	}
}

void BossCutIn::RenderModel() {
	if (!IsActive() || !content_.model) { return; }
	auto& render = GameContext::GetInstance().Render();

	if (!renderTexture_) {
		renderTexture_ = render.CreateRenderTexture(kTextureSize, kTextureSize, kClearColor);
		pictureTexture_ = std::make_shared<Texture>(0);
		pictureTexture_->SetResource(renderTexture_->GetColorResource());
		pictureTexture_->SetSRVHandle(renderTexture_->GetSRVHandle());
		picture_->SetTexture(pictureTexture_);
		pictureShadow_->SetTexture(pictureTexture_);
	}

	// ボスを見る位置にカメラを置く(モデルは原点にいる)
	const BossCutInTuning& tuning = BossCutInTuning::Get();
	const float yaw = tuning.cameraYaw * kDegToRad;
	const float pitch = tuning.cameraPitch * kDegToRad;
	const Vector3 forward = { std::cos(pitch) * std::sin(yaw), -std::sin(pitch), std::cos(pitch) * std::cos(yaw) };
	const Vector3 target = { 0.0f, content_.radius * tuning.lookHeight, 0.0f };
	camera_->transform_ = { { 1.0f, 1.0f, 1.0f }, { pitch, yaw, 0.0f }, target - forward * (content_.radius * tuning.cameraDistance) };
	camera_->Update();
	camera_->projectionMatrix_ = MakePerspectiveFovMatrix(Camera::kFovY, renderTexture_->GetAspect(), kNearClip, kFarClip);

	// 光はカメラの向きから、少し上から当てる
	DirectionalLight light;
	light.direction = Normalize(Vector3{ forward.x, -kLightDown, forward.z });
	render.SetPreviewDirectionalLight(light);

	content_.model->Update();
	render.BeginRenderTexture(renderTexture_.get(), camera_.get());
	render.DrawModel(content_.model.get());
	render.EndRenderTexture();
	hasPicture_ = true;
}

void BossCutIn::Draw() {
	if (!IsActive()) { return; }
	auto& ctx = GameContext::GetInstance();

	const float inRate = phase_ == Phase::In ? EaseOut(GetPhaseRate()) : 1.0f;
	const float outRate = phase_ == Phase::Out ? EaseIn(GetPhaseRate()) : 0.0f;
	const float alpha = inRate * (1.0f - outRate);

	// 画面全体を暗くする(縦横比が違うときの余白も含めて)
	const WindowConfig::UIRect screen = ctx.GetUIVisibleRect();
	const Vector2 screenCenter = screen.origin + screen.size * 0.5f;
	DrawRect(*dim_, screenCenter, screen.size, WithAlpha(kDimColor, alpha));

	DrawBand(inRate, outRate);
	DrawPicture(inRate, outRate, alpha);
	DrawTexts(inRate, outRate, alpha);
	DrawSkipGuide(alpha);

	// 始まりの光
	const float flash = 1.0f - totalTime_ / kFlashTime;
	if (flash > 0.0f) { DrawRect(*flash_, screenCenter, screen.size, WithAlpha(kFlashColor, flash)); }
}

void BossCutIn::DrawRect(Sprite& sprite, const Vector2& center, const Vector2& size, const Vector4& color) {
	sprite.SetPosition(center);
	sprite.SetSize(size);
	sprite.SetColor(color);
	GameContext::GetInstance().Render().DrawSprite(&sprite);
}

void BossCutIn::DrawBand(float inRate, float outRate) {
	// 帯は左から入って右へ抜ける。縁の線は反対向きに動く
	const Vector2 along = { std::cos(kBandAngle), std::sin(kBandAngle) };
	const Vector2 across = { -along.y, along.x };	// 帯の下向き
	const float slide = (inRate - 1.0f + outRate) * kBandSlide;

	DrawRect(*band_, kBandCenter + along * slide, kBandSize, kBandColor);
	const Vector2 lineOffset = across * (kBandSize.y * 0.5f + kLineGap);
	const Vector2 lineSize = { kBandSize.x, kLineWidth };
	DrawRect(*lineTop_, kBandCenter - lineOffset - along * slide, lineSize, kLineColor);
	DrawRect(*lineBottom_, kBandCenter + lineOffset - along * slide, lineSize, kLineColor);
}

void BossCutIn::DrawPicture(float inRate, float outRate, float alpha) {
	if (!hasPicture_) { return; }
	const Vector2 size = { kPictureSize, kPictureSize };
	const float slide = (inRate - 1.0f + outRate) * kPictureSlide + totalTime_ * kPictureDrift;
	const Vector2 center = kPictureCenter + Vector2{ slide, 0.0f };
	DrawRect(*pictureShadow_, center + kPictureShadowOffset, size, WithAlpha(kShadowColor, alpha));
	DrawRect(*picture_, center, size, { 1.0f, 1.0f, 1.0f, alpha });
}

void BossCutIn::DrawTexts(float inRate, float outRate, float alpha) {
	auto& render = GameContext::GetInstance().Render();

	TextStyle nameStyle;
	nameStyle.size = kNameSize;
	nameStyle.color = WithAlpha(UIStyle::kValueColor, alpha);
	nameStyle.outlineWidth = kNameOutline;
	nameStyle.outlineColor = WithAlpha(kOutlineColor, alpha);
	Vector2 nameSize = render.MeasureString(content_.name, nameStyle);
	if (nameSize.x > kNameMaxWidth) {
		nameStyle.size *= kNameMaxWidth / nameSize.x;
		nameSize = render.MeasureString(content_.name, nameStyle);
	}

	// 右から入って左へ抜ける(姿と反対向き)
	const float slide = (1.0f - inRate - outRate) * kTextSlide + totalTime_ * kTextDrift;
	const Vector2 namePos = kNameCenter + Vector2{ slide, 0.0f } - nameSize * 0.5f;
	render.DrawString(content_.name, namePos, nameStyle);

	if (content_.title.empty()) { return; }
	TextStyle titleStyle = nameStyle;
	titleStyle.size = kTitleSize;
	titleStyle.color = WithAlpha(kTitleColor, alpha);
	titleStyle.outlineWidth = UIStyle::kTextOutlineWidth;
	const Vector2 titleSize = render.MeasureString(content_.title, titleStyle);
	render.DrawString(content_.title, { namePos.x, namePos.y - kTitleGap - titleSize.y }, titleStyle);
}

void BossCutIn::DrawSkipGuide(float alpha) {
	if (totalTime_ < kSkipLockTime) { return; }
	auto& ctx = GameContext::GetInstance();
	TextStyle style;
	style.size = kSkipGuideSize;
	style.color = WithAlpha(UIStyle::kLabelColor, alpha);
	style.outlineWidth = UIStyle::kTextOutlineWidth;
	style.outlineColor = WithAlpha(kOutlineColor, alpha);
	const std::string text = ctx.Input().gamepad.IsConnected() ? "A : スキップ" : "Space / クリック : スキップ";
	ctx.Render().DrawString(text, kSkipGuideRightBottom - ctx.Render().MeasureString(text, style), style);
}
