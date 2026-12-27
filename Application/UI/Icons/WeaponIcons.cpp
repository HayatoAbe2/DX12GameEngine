#include "WeaponIcons.h"
#include "Objects/Weapon/Weapon.h"
#include "Objects/Weapon/WeaponManager/WeaponManager.h"
#include "Engine/Graphics/GPUResource/RenderTexture/RenderTexture.h"
#include <algorithm>
#include <cassert>
#include <filesystem>
#include <format>

#ifdef USE_IMGUI
#include "imgui.h"
#endif

namespace {
	constexpr const char* kModelDir = "Resources/Models/Weapons";
	// モデルが見つからない・描き終わっていないときの画像
	constexpr const char* kFallbackIconPath = "Resources/Images/UI/Icons/weapon.png";
	constexpr const char* kWhitePath = "Resources/Debug/White1x1.png";

	constexpr uint32_t kIconTextureSize = 128;			// アイコンの大きさ(px)
	const Vector4 kClearColor = { 0.0f, 0.0f, 0.0f, 0.0f };	// 背景(透明)
	const Vector4 kSilhouetteColor = { 0.0f, 0.0f, 0.0f, 1.0f };	// シルエットの色
	constexpr float kIconMargin = 1.35f;				// モデルの周りの余白(倍率)
	constexpr float kMinHalfSize = 0.01f;				// モデルが小さすぎるときの大きさ
	constexpr float kCameraGap = 1.0f;					// モデルの端からカメラまでの距離
	constexpr float kNearClip = 0.01f;
	constexpr float kLightDown = 0.6f;					// 光を上から当てる度合い(通常のライティングのとき)
	constexpr size_t kMaxIconCount = 24;				// アイコンの数の上限(超えたら使っていないものを消す)
}

WeaponIcons::WeaponIcons() {
	// シーンを作り直すときは、前のシーンが破棄される前に次のシーンで作られるので、新しい方を使う
	instance_ = this;

	auto& asset = GameContext::GetInstance().Asset();
	fallback_ = asset.LoadTexture(kFallbackIconPath);
	camera_ = std::make_unique<Camera>();
}

WeaponIcons::~WeaponIcons() {
	if (instance_ == this) { instance_ = nullptr; }
}

WeaponIcons& WeaponIcons::Get() {
	assert(instance_);
	return *instance_;
}

std::string WeaponIcons::MakeKey(const std::string& modelName, const WeaponModelOffset& o) {
	// 銃口は見た目に関係ないので含めない
	return std::format("{}|{}|{},{},{}|{},{},{}|{},{},{}", modelName, o.scale,
		o.rotate.x, o.rotate.y, o.rotate.z, o.translate.x, o.translate.y, o.translate.z,
		o.color.x, o.color.y, o.color.z);
}

std::shared_ptr<Texture> WeaponIcons::GetTexture(const WeaponData& data) {
	const std::string key = MakeKey(data.modelName, data.modelOffset);
	if (auto it = entries_.find(key); it != entries_.end()) {
		return it->second.texture;
	}

	if (entries_.size() >= kMaxIconCount) { RemoveUnused(); }
	if (entries_.size() >= kMaxIconCount) {
		// まだ多い(すべて使用中)ときは、代わりの画像のまま
		return fallback_;
	}

	// 描き終わるまでは代わりの画像を見せる
	Entry entry;
	entry.modelName = data.modelName;
	entry.offset = data.modelOffset;
	entry.texture = std::make_shared<Texture>(0);
	entry.texture->SetResource(fallback_->GetResource());
	entry.texture->SetSRVHandle(fallback_->GetSRVHandle());
	return entries_.emplace(key, std::move(entry)).first->second.texture;
}

void WeaponIcons::Prepare(const WeaponManager& weaponManager) {
	for (const std::string& name : weaponManager.GetWeaponNames()) {
		if (const WeaponData* data = weaponManager.GetWeaponData(name)) {
			GetTexture(*data);
		}
	}
}

void WeaponIcons::RemoveUnused() {
	std::erase_if(entries_, [](const auto& pair) {
		// ここだけが持っている = どのスプライトも使っていない
		return pair.second.texture.use_count() == 1;
	});
}

void WeaponIcons::BakePending() {
	// 前のフレームで描いたモデルは、GPU が使い終わっている
	bakedModel_.reset();

	for (auto& [key, entry] : entries_) {
		if (!entry.baked) {
			Bake(entry);
			return;
		}
	}
}

void WeaponIcons::Bake(Entry& entry) {
	entry.baked = true;

	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	// モデル
	if (entry.modelName.empty() || !std::filesystem::exists(std::filesystem::path(kModelDir) / entry.modelName)) {
		entry.missing = true;
		return;
	}
	std::unique_ptr<Model> model = ctx.Asset().LoadModel(kModelDir, entry.modelName);
	if (!model) {
		entry.missing = true;
		return;
	}
	const Matrix4x4 rootMatrix = Weapon::ApplyModelOffsetToModel(model.get(), entry.offset);
	Weapon::ApplyModelColor(model.get(), entry.offset);
	Vector3 minPos{};
	Vector3 maxPos{};
	if (!Weapon::GetModelBounds(model.get(), rootMatrix, minPos, maxPos)) {
		entry.missing = true;
		return;
	}
	const Vector3 center = (minPos + maxPos) * 0.5f;
	const Vector3 half = (maxPos - minPos) * 0.5f;

	// シルエットは、ライティングなしの黒一色
	if (style_ == Style::Silhouette) {
		for (Material* material : model->GetMaterials()) {
			MaterialData data = material->GetData();
			data.color = kSilhouetteColor;
			data.enableLighting = false;
			material->SetData(data);
		}
	}

	// カメラ: +X側から横向きに見る(武器の前 +Z が右)。正射影で、モデル全体が収まる範囲を写す
	const float halfView = (std::max)((std::max)(half.y, half.z), kMinHalfSize) * kIconMargin;
	const float distance = half.x + kCameraGap;
	camera_->transform_ = { { 1.0f, 1.0f, 1.0f }, { 0.0f, -std::numbers::pi_v<float> *0.5f, 0.0f }, { center.x + distance, center.y, center.z } };
	camera_->Update();
	camera_->projectionMatrix_ = MakeOrthographicMatrix(-halfView, halfView, halfView, -halfView, kNearClip, distance + half.x + kCameraGap);

	// 光はカメラの向きから、少し上から当てる
	DirectionalLight light;
	light.direction = Normalize(Vector3{ -1.0f, -kLightDown, 0.0f });
	render.SetPreviewDirectionalLight(light);

	// 描画
	if (!entry.renderTexture) {
		entry.renderTexture = render.CreateRenderTexture(kIconTextureSize, kIconTextureSize, kClearColor);
	}
	render.BeginRenderTexture(entry.renderTexture.get(), camera_.get());
	render.DrawModel(model.get());
	render.EndRenderTexture();

	// スプライトが持っているテクスチャの中身を差し替える
	entry.texture->SetResource(entry.renderTexture->GetColorResource());
	entry.texture->SetSRVHandle(entry.renderTexture->GetSRVHandle());

	bakedModel_ = std::move(model);
}

void WeaponIcons::SetStyle(Style style) {
	if (style_ == style) { return; }
	style_ = style;
	// 描き直す(描き終わるまでは前の絵のまま)
	for (auto& [key, entry] : entries_) {
		if (!entry.missing) { entry.baked = false; }
	}
}

void WeaponIcons::DrawImGui() {
#ifdef USE_IMGUI
	constexpr float kImageSize = 64.0f;
	constexpr int kColumns = 4;

	if (!ImGui::Begin("武器アイコン")) {
		ImGui::End();
		return;
	}
	int style = int(style_);
	bool changed = ImGui::RadioButton("シルエット", &style, int(Style::Silhouette));
	ImGui::SameLine();
	changed |= ImGui::RadioButton("ライティング", &style, int(Style::Lit));
	if (changed) { SetStyle(Style(style)); }

	ImGui::Text("アイコン数: %d / %d", int(entries_.size()), int(kMaxIconCount));
	int index = 0;
	for (const auto& [key, entry] : entries_) {
		if (index % kColumns != 0) { ImGui::SameLine(); }
		ImGui::Image((ImTextureID)entry.texture->GetSRVHandle().ptr, ImVec2(kImageSize, kImageSize));
		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("%s%s", entry.modelName.c_str(), entry.missing ? " (モデルなし)" : "");
		}
		++index;
	}
	ImGui::End();
#endif
}

// ---- WeaponIconSprite ----

WeaponIconSprite::WeaponIconSprite() {
	auto& asset = GameContext::GetInstance().Asset();
	for (int i = 0; i < kPartCount; ++i) {
		parts_[i] = asset.LoadSprite(i == kWeapon ? kFallbackIconPath : kWhitePath);
	}
}

WeaponIconSprite::~WeaponIconSprite() = default;

void WeaponIconSprite::SetWeapon(const WeaponData& data) {
	const std::string key = WeaponIcons::MakeKey(data.modelName, data.modelOffset);
	if (key == key_) { return; }
	key_ = key;
	parts_[kWeapon]->SetTexture(WeaponIcons::Get().GetTexture(data));
}

void WeaponIconSprite::Draw() {
	auto& render = GameContext::GetInstance().Render();

	const Vector2 topLeft = position_ - Vector2{ size_.x * pivot_.x, size_.y * pivot_.y };
	const float border = (std::min)(size_.x, size_.y) * kBorderRate;
	const Vector4 borderColor = { color_.x * kBorderShade, color_.y * kBorderShade, color_.z * kBorderShade, color_.w };
	const Vector4 innerColor = { color_.x * kInnerShade, color_.y * kInnerShade, color_.z * kInnerShade, color_.w * kInnerAlpha };

	auto place = [this](Part part, const Vector2& pos, const Vector2& size, const Vector4& color) {
		Sprite* sprite = parts_[part].get();
		sprite->SetPosition(pos);
		sprite->SetSize(size);
		sprite->SetColor(color);
		};
	// 枠(上下は端まで、左右はその間)
	place(kTop, topLeft, { size_.x, border }, borderColor);
	place(kBottom, topLeft + Vector2{ 0.0f, size_.y - border }, { size_.x, border }, borderColor);
	place(kLeft, topLeft + Vector2{ 0.0f, border }, { border, size_.y - border * 2.0f }, borderColor);
	place(kRight, topLeft + Vector2{ size_.x - border, border }, { border, size_.y - border * 2.0f }, borderColor);
	// 中(半透明)
	place(kInner, topLeft + Vector2{ border, border }, size_ - Vector2{ border * 2.0f, border * 2.0f }, innerColor);
	// 武器の絵(色は付けない。透明度だけ合わせる)
	place(kWeapon, topLeft, size_, { 1.0f, 1.0f, 1.0f, color_.w });

	for (auto& sprite : parts_) {
		render.DrawSprite(sprite.get());
	}
}
