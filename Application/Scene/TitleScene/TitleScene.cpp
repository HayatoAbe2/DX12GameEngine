#include "TitleScene.h"
#include "Sound/SePlayer.h"
#include "Sound/BgmPlayer.h"
#include "Sound/SoundSettings.h"

TitleScene::~TitleScene() {
}

void TitleScene::Initialize() {
	// 保存した音量を読み込む(最初の1回だけ)
	SoundSettings::Get();
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();
	auto& audio = ctx.Audio();
	auto& scene = ctx.Scene();
	auto& render = ctx.Render();

	audio.SoundLoad(L"Resources/Sounds/SE/press.mp3");

	debugCamera_ = std::make_unique<DebugCamera>();
	debugCamera_->Initialize();
	camera_ = std::make_unique<Camera>();
	camera_->transform_.translate = kCameraPos;
	camera_->transform_.rotate = kCameraRot;
	render.SetCamera(camera_.get());

	logo_ = asset.LoadSprite("Resources/Images/Text/logo_ai.png");
	logo_->SetPivot({ 0.5f,0.5f });
	logo_->SetSize(kLogoSize);
	logo_->SetPosition(ctx.GetUISize() / 2.0f + kLogoOffset);
	control_ = asset.LoadSprite("Resources/Images/Text/pressAny.png");
	control_->SetPivot({ 0.5f,0.5f });
	control_->SetSize(kControlSize);
	control_->SetPosition(ctx.GetUISize() / 2.0f + kControlOffset);

	// Skybox
	skybox_ = asset.LoadTexture("Resources/Debug/Sky/skybox.dds");
	// ゲームシーンの霧を切る(通常のSkyboxで描画)
	ctx.Light().GetEnvironment().enabled = 0;
	
	// フェード
	fade_ = std::make_unique<Fade>();

	// BGM
	BgmPlayer::Get().Play(BgmPlayer::kMainBgm);

	video_ = asset.LoadVideo("Resources/Video/Demo.mp4", true);
	if (video_->IsOpen()) {
		videoSprite_ = asset.LoadSprite(video_->GetTexture());
		videoSprite_->SetSize(ctx.GetUISize());
		video_->Play();
	}
}

void TitleScene::Update() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();
	auto& scene = ctx.Scene();

	// BGMのフェードを進める
	BgmPlayer::Get().Update();

	camera_->Update(debugCamera_.get());

	debugCamera_->Update();

	fade_->Update();
	if ((input.keyboard.IsAnyTrigger() || input.gamepad.IsAnyTrigger()) &&
		fade_->GetPhase() == FadePhase::None) {
		fade_->StartFadeOut();
		SePlayer::Play(L"Resources/Sounds/SE/press.mp3");
	}

	if (fade_->GetPhase() == FadePhase::Faded) {
			scene.SceneChange("Game");
	}

	if (video_ && video_->IsOpen()) { video_->Update(ctx.GetDeltatime()); }
}

void TitleScene::Draw() {
	BaseScene::Draw();
	auto& render = GameContext::GetInstance().Render();
	
	render.DrawSkybox(skybox_.get());
	if (videoSprite_) { render.DrawSprite(videoSprite_.get()); }
	render.DrawSprite(logo_.get());
	render.DrawSprite(control_.get());
	fade_->Draw();
}
