#include "GameScene.h"
#include "Engine/SceneObject/Model/InstancedModel.h"
#include "Effect/HitStop/HitStop.h"
#include "RunStats/RunStats.h"
#include "RunRandom/RunRandom.h"
#include "UI/UISettings.h"
#include "UI/Icons/MenuInput.h"
#include "Map/FloorSetting.h"
#include "Data/RoomPlanSerializer.h"
#include "Tuning/CharacterTuning.h"
#include "Tuning/TuningParams.h"
#include <numbers>

namespace {
	// カメラのプレイヤーからの位置
	constexpr Vector3 kCameraFollowOffset = { 0.0f, 30.0f, -19.0f };
}

GameScene::~GameScene() {
	// ※ ログはここでは閉じない(シーン切り替えでは、次のシーンの Initialize の後にここが呼ばれるため)
}

RunLogger::Snapshot GameScene::MakeLogSnapshot() const {
	RunLogger::Snapshot s;
	if (floorManager_) {
		s.depth = floorManager_->GetCurrentDepth();
		s.roomType = floorManager_->GetCurrentType();
		s.difficulty = floorManager_->GetCurrentPlan().difficulty;
	}
	if (player_) {
		s.hp = player_->GetHP();
		s.maxHp = player_->GetMaxHP();
		s.money = player_->GetWallet().GetCurrentMoney();
		if (Weapon* weapon = player_->GetWeapon()) { s.mainWeapon = weapon->GetData().GetDisplayName(); }
		if (Weapon* weapon = player_->GetSubWeapon()) { s.subWeapon = weapon->GetData().GetDisplayName(); }
		for (Passive* passive : player_->GetPassives()) {
			s.passives.push_back(passive->GetName());
		}
	}
	return s;
}

void GameScene::Initialize() {
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();
	auto& render = ctx.Render();
	auto& light = ctx.Light();

	// ランの記録(最初の1回だけ消す)
	if (!isRunStarted_) {
		RunStats::Get().Reset();
		// 乱数のシードを決める(指定があればそのシード)
		RunRandom::Get().StartRun();
		// ログ(1ランで1ファイル)
		RunLogger::Get().StartRun(RunRandom::Get().GetSeed());
		isRunStarted_ = true;
	}
	isPause_ = false;
	pendingScene_.clear();

	// プレイヤー・キャラクターの調整値(JSON から読み込み、ImGui の Tuning ウィンドウに出す)
	RegisterCharacterTuning();

	DirectionalLight directionalLight;
	directionalLight.direction = { 0,-1,0 };
	directionalLight.intensity = 0.2f;
	light.SetDirectionalLight(directionalLight);

	// ダンジョンの霧(背景もSkyboxの代わりに霧になる)。値はImGuiのEnvironmentで調整できる
	EnvironmentSettings& environment = light.GetEnvironment();
	environment = EnvironmentSettings{};
	environment.enabled = 1;

	debugCamera_ = std::make_unique<DebugCamera>();
	debugCamera_->Initialize();
	camera_ = std::make_unique<Camera>();
	camera_->transform_.rotate = { 1.0f,0,0 };
	render.SetCamera(camera_.get());

	LoadSound();

	// Skybox
	skybox_ = asset.LoadTexture("Resources/Debug/Sky/skybox.dds");

	// タイル
	mapTile_ = std::make_unique<MapTile>();
	mapTile_->Initialize();

	// 確率
	randomSettings_ = std::make_unique<RandomSettings>();

	// フロア生成
	floorManager_ = std::make_unique<FloorManager>();

	// 弾
	bulletManager_ = std::make_unique<BulletManager>();

	// ダメージエリア
	damageAreaManager_ = std::make_unique<DamageAreaManager>();

	// 敵
	enemyManager_ = std::make_unique<EnemyManager>(floorManager_.get());

	// 武器マネージャー
	weaponManager_ = std::make_unique<WeaponManager>();
	weaponManager_->Initialize();

	// アイテムマネージャー
	itemManager_ = std::make_unique<ItemManager>();
	itemManager_->Initialize(weaponManager_.get(), enemyManager_.get(), bulletManager_.get());

	// マップ判定
	mapCheck_ = std::make_unique<MapCheck>(mapTile_->GetMap(), mapTile_->GetTileSize());

	// プレイヤー
	player_ = std::make_unique<Player>();
	player_->Initialize(itemManager_.get(), mapCheck_.get());
	player_->SetWeapon(weaponManager_->GetWeapon(0));

	// エフェクト
	effectManager_ = std::make_unique<EffectManager>();
	effectManager_->Initialize();
	enemyManager_->SetEffectManager(effectManager_.get());
	itemManager_->SetEffectManager(effectManager_.get());

	// 当たり判定
	collisionSystem_ = std::make_unique<CollisionSystem>(effectManager_.get(), bulletManager_.get(), damageAreaManager_.get(), enemyManager_.get(), camera_.get());

	// フェード
	fade_ = std::make_unique<Fade>();

	// リザルト
	result_ = std::make_unique<Result>(fade_.get());

	mapTile_->UpdateMapChange(enableEditMode_);
	Reset();

	// マップ生成より後
	SetupFloor();
	RunStats::Get().EnterRoom(floorManager_->GetCurrentType(), floorManager_->GetCurrentDepth(), floorManager_->GetMaxDepth());
	RunLogger::Get().EnterRoom(MakeLogSnapshot(), -1);

	isLoaded_ = false;

	player_->Update(camera_.get(), bulletManager_.get());

	// UI描画システム
	uiDrawer_ = std::make_unique<UIDrawer>(player_.get(), floorManager_.get(), itemManager_.get());

	// ポーズメニュー
	pauseMenu_ = std::make_unique<PauseMenu>(player_.get(), floorManager_.get());

	// エディタ
	spawnEditor_ = std::make_unique<SpawnRateEditor>();
	enemyEditor_ = std::make_unique<EnemyEditor>();
	weaponEditor_ = std::make_unique<WeaponEditor>();
	floorEditor_ = std::make_unique<FloorEditor>();

	Update();

	weaponEditor_->SetOnApplied([this] { weaponManager_->Reload(); });
	enemyEditor_->SetOnApplied([this] { enemyManager_->ReloadEnemyData(); });
	floorEditor_->SetOnApplied([this] { floorManager_->ReloadConfig(); });
	floorEditor_->SetOnRegenerate([this] { regenerateFloorRequested_ = true; });

	// エディタの「出す」ボタン(保存して出す場合も、保存で再読み込みされた後に呼ばれる)
	weaponEditor_->SetOnSpawn([this](const std::string& name) {
		itemManager_->SetSpawn(player_->GetTransform().translate, name);
		});
	enemyEditor_->SetOnSpawn([this](const std::string& name) {
		enemyManager_->RequestSpawn(GetDebugEnemySpawnPos(), weaponManager_.get(), name);
		});
}

void GameScene::Update() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();
	auto& audio = ctx.Audio();
	auto& scene = ctx.Scene();

	// UIの表示切り替え(動画撮影用)
	if (input.keyboard.IsTrigger(DIK_F1)) {
		UISettings::Cycle();
	}

	// フロアエディタからの作り直し
	if (regenerateFloorRequested_ && phase_ == Phase::GAME) {
		regenerateFloorRequested_ = false;
		RegenerateFloor();
	}

	switch (phase_) {
	case Phase::GAME:
		// フェードアウト終了時
		if (fade_->GetPhase() == FadePhase::Faded) {
			// ポーズメニューで選んだシーンへ
			if (!pendingScene_.empty()) {
				RunLogger::Get().EndRun(RunLogger::EndReason::Quit, MakeLogSnapshot());
				scene.SceneChange(pendingScene_);
				break;
			}

			if (isBossExited_ || player_->IsDead()) {
				// リザルト移行(ボス部屋を出たらクリア)
				RunStats::Get().isCleared = isBossExited_ || !player_->IsDead();
				RunLogger::Get().EndRun(RunStats::Get().isCleared ? RunLogger::EndReason::Clear : RunLogger::EndReason::Death, MakeLogSnapshot());
				isBossExited_ = false;
				isRoomMoving_ = false;
				phase_ = Phase::RESULT;
				fade_->StartFadeIn();
			} else if (isRoomMoving_) {
				// 次の部屋
				MoveToNextRoom(nextDirection_);

				isRoomMoving_ = false;
			} else {
				// 次のフロア
				Reset();
				Initialize();

				fade_->StartFadeIn();
			}
			break;
		}

		if (!enableEditMode_) {
			if (isPause_) {
				// ポーズ中(移動先を選んだ後はフェードを待つ)
				if (pendingScene_.empty()) {
					switch (pauseMenu_->Update()) {
					case PauseMenu::Action::Resume:
						isPause_ = false;
						break;
					case PauseMenu::Action::Restart:
						pendingScene_ = "Game";
						fade_->StartFadeOut();
						break;
					case PauseMenu::Action::Title:
						pendingScene_ = "Title";
						fade_->StartFadeOut();
						break;
					default:
						break;
					}
				}

			} else if (HitStop::Update(ctx.GetDeltatime())) {
				// ヒットストップ中はゲームを止める(描画は続く)
			} else {

				// ポーズを開く(フェード中・死亡後は開かない)
				if (MenuInput::PauseToggle() && !fade_->IsActive() && fade_->GetPhase() == FadePhase::None && !player_->IsDead()) {
					isPause_ = true;
					pauseMenu_->Open();
					break; // returnだと最後のカメラ更新を飛ばすのでbreak
				}

				if (!fade_->IsActive() && fade_->GetPhase() == FadePhase::None) {
					// プレイ時間
					RunStats::Get().playTime += ctx.GetDeltatime();

					// プレイヤー処理
					player_->Update(camera_.get(), bulletManager_.get(), enemyManager_.get());

					// ゲームオーバー
					if (player_->IsDead()) {
						fade_->StartFadeOut(1.5f);
					}

					// 次の部屋移動判定
					for (auto& connector : floorManager_->GetConnector()) {
						if (CheckCollision(ToXZ(player_->GetTransform().translate), connector.collider)) {
							// 最後の部屋(ボス)の出口(つながる部屋がない)に入ったらクリア
							bool toGoal = connector.connectedRoom == nullptr;
							if (toGoal) {
								if (!isBossExited_) {
									audio.SoundPlay(L"Resources/Sounds/SE/warp.mp3", false);
								}
								isBossExited_ = true;
							} else {
								isRoomMoving_ = true;
								nextDirection_ = connector.direction;
							}
							fade_->StartFadeOut();
						}
					}
				}

				// カメラ追従
				camera_->transform_.translate = player_->GetTransform().translate + kCameraFollowOffset;

				// 敵
				if (!enableEditMode_) {
					enemyManager_->Update(mapCheck_.get(), player_.get(), bulletManager_.get(), itemManager_.get());
					mapCheck_->SetRoomState(floorManager_->GetCurrentRoomState());
				}

				// 弾の処理
				bulletManager_->Update(mapCheck_.get(), effectManager_.get(), damageAreaManager_.get());

				// ダメージエリア処理
				damageAreaManager_->Update();

				// 衝突判定
				collisionSystem_->Update(player_.get(), mapCheck_.get());

				// アイテム
				itemManager_->Update(player_.get(), floorManager_->GetCurrentRoomState());

				// マップ
				mapTile_->UpdateMapChange(enableEditMode_);
				mapTile_->Update(enemyManager_->GetEnemies().size() == 0);
				mapCheck_->Update(mapTile_->GetMap());

				floorManager_->Update(enemyManager_.get(), itemManager_->IsRewardFinished());

				// バリアの出現・消滅エフェクト
				RoomState roomState = floorManager_->GetCurrentRoomState();
				if (IsBarrierActive(roomState) != IsBarrierActive(prevRoomState_)) {
					effectManager_->SpawnBarrierEffect(GetBarrierPositions(), IsBarrierActive(roomState));
				}
				prevRoomState_ = roomState;

				// 漂う光の粒はプレイヤーの周りに出す
				effectManager_->SetAmbientCenter(player_->GetTransform().translate);
				effectManager_->Update();

				uiDrawer_->Update();
			}
		}

		mapTile_->UpdateMapChange(enableEditMode_);
		enemyManager_->SpawnCheck(player_->GetTransform().translate, mapCheck_.get());

		if (enableEditMode_) {
			isLoaded_ = false;
		} else {
			// 編集の反映,再配置
			if (!isLoaded_) {
				 itemManager_->SetReward(floorManager_->GetCurrentPlan().reward);
				itemManager_->Load();
				enemyManager_->Load(weaponManager_.get(), randomSettings_.get());
			}

			isLoaded_ = true;
		}

		break;
	case Phase::RESULT:
		result_->Update(floorManager_.get(), player_.get());
	}

	debugCamera_->Update();
	camera_->Update(debugCamera_.get());
}

void GameScene::Draw() {
	fade_->Update();

	auto& ctx = GameContext::GetInstance();
	auto& light = ctx.Light();
	light.DrawLightImGui();
	auto& render = ctx.Render();
	if (phase_ == Phase::RESULT) {
		// グレースケールはリザルトの文字やアイコンの色まで消してしまうので使わない(暗くするのはリザルト側)
		render.AddPostEffect(PostEffectType::Vignette);
	} else {
		render.AddPostEffect(PostEffectType::Outline);
	}

	if (fade_->GetPhase() != FadePhase::None) {
		render.AddPostEffect(PostEffectType::RadialBlur);
	}

	// 霧の基準点をプレイヤーに合わせ、霧を流す
	EnvironmentSettings& environment = light.GetEnvironment();
	environment.fogCenter = player_->GetTransform().translate;
	environment.time += ctx.GetDeltatime();

	//-------------------------------------------------
	// 1. 不透明なもの(深度を書くモデル)
	//-------------------------------------------------
	BaseScene::DrawOpaqueObjects();	// 地形など
	player_->Draw(camera_.get());
	enemyManager_->Draw();
	itemManager_->Draw();

	// 霧の背景。不透明なものの後(描かれていない部分だけに描く)、透明なものの前に描く
	render.DrawSkybox(skybox_.get());

	//-------------------------------------------------
	// 2. アウトライン用マスク(不透明なものをすべて描いた後: 隠れた部分には描かない)
	//-------------------------------------------------
	if (phase_ != Phase::RESULT) {
		render.BeginPass(RenderPass::OutlineMask);
		player_->DrawOutline();
		enemyManager_->DrawOutline();
		itemManager_->DrawOutline();
		BaseScene::DrawOutline();
		render.BeginPass(RenderPass::Scene);
	}

	//-------------------------------------------------
	// 3. 透明なもの(パーティクル・エフェクト・ワールド上のアイコンなど)
	//    すべての不透明なものの後に描くので、手前のモデルに隠れる部分には描かれず、
	//    描いた範囲にはアウトライン用マスクに覆われている印が付く
	//-------------------------------------------------
	BaseScene::DrawTransparentObjects();
	player_->DrawTransparent();
	enemyManager_->DrawTransparent();
	bulletManager_->Draw(camera_.get());
	itemManager_->DrawTransparent();
	effectManager_->Draw(camera_.get());

	//-------------------------------------------------
	// 4. 画面に固定のUI
	//-------------------------------------------------

	// ui(ポーズ中・リザルト中は出さない)
	if (!enableEditMode_ && phase_ == Phase::GAME && !isPause_ && UISettings::ShowUI()) {
		uiDrawer_->Draw();
	}

	// ポーズメニュー
	if (isPause_ && pendingScene_.empty()) {
		pauseMenu_->Draw();
	}

	// リザルト
	if (phase_ == Phase::RESULT) {
		result_->Draw();
	}

	fade_->Draw();

#ifdef USE_IMGUI
	TuningParams::Get().DrawImGui();
	spawnEditor_->Draw(enemyManager_->GetEnemyNames());
	floorEditor_->Draw();
	weaponEditor_->Draw();
	// 編集中のモデルの補正を、プレイヤーが持っている同じ武器にすぐ反映する(保存前に見た目を確認できる)
	{
		std::string name;
		WeaponModelOffset offset;
		if (weaponEditor_->GetEditingModelOffset(name, offset)) {
			for (Weapon* weapon : { player_->GetWeapon(), player_->GetSubWeapon() }) {
				if (weapon && weapon->GetData().name == name) { weapon->SetModelOffset(offset); }
			}
		}
	}
	enemyEditor_->Draw(
		weaponManager_->GetEnemyAttackNames(),
		[this](const std::string& name) {
			return weaponManager_->GetEnemyAttackData(name);
		});
#endif
}

void GameScene::Reset() {
	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();

	scene.Reset();
	enemyManager_->Reset();
	itemManager_->Reset();
	bulletManager_->Reset();
	player_->Stop();

	// プレイヤー位置
	Vector3 pos = { floorManager_->GetStartPos().x, 0, floorManager_->GetStartPos().y };
	player_->SetTransform({ { 1,1,1 }, { 0,0,0 }, pos });

	isLoaded_ = false;
	mapCheck_->Reset(mapTile_->GetMap(), mapTile_->GetTileSize());
}

void GameScene::MoveToNextRoom(Direction direction) {
	// ログ: 部屋を出る(持っている武器などもここで記録)
	RunLogger::Get().ExitRoom(MakeLogSnapshot());

	Reset();
	fade_->StartFadeIn();

	// 部屋ごとの乱数を用意する(部屋の読み込みより前)
	RunRandom::Get().EnterRoom(floorManager_->GetCurrentDepth() + 1, int(direction));

	// 次の部屋ロード
	floorManager_->LoadNextRoom(direction);
	RunStats::Get().EnterRoom(floorManager_->GetCurrentType(), floorManager_->GetCurrentDepth(), floorManager_->GetMaxDepth());
	RunLogger::Get().EnterRoom(MakeLogSnapshot(), int(direction));
	// その次の部屋内容を用意する
	floorManager_->PlanNextRooms(randomSettings_.get());
	if (kSaveFloorPlan) { floorManager_->SaveFloorPlan(kFloorPlanPath); }

	// プレイヤー位置
	Vector3 pos = { floorManager_->GetStartPos().x, 0, floorManager_->GetStartPos().y };
	player_->SetTransform({ { 1,1,1 }, { 0,0,0 }, pos });
}

void GameScene::SetupFloor() {
	// 最初の部屋の乱数を用意する(部屋の読み込みより前)
	RunRandom::Get().EnterRoom(0, 0);
	floorManager_->Initialize();

	// 予定ファイルの内容を反映する(抽選より先に読む。ファイルにない部屋は、このあと抽選される)
	if (kLoadFloorPlan) {
		std::vector<DataIssue> issues;
		if (floorManager_->LoadFloorPlan(kFloorPlanPath, &issues)) {
			for (auto& issue : RoomPlanSerializer::ValidateTree(*floorManager_->GetRoot(), enemyManager_->GetEnemyNames())) {
				issues.push_back(std::move(issue));
			}
		}
		for (const auto& issue : issues) {
			OutputDebugStringA(((issue.isError ? "[FloorPlan error] " : "[FloorPlan warn] ") + issue.message + "\n").c_str());
		}
	}

	floorManager_->PlanNextRooms(randomSettings_.get());
	if (kSaveFloorPlan) { floorManager_->SaveFloorPlan(kFloorPlanPath); }
}

void GameScene::RegenerateFloor() {
	Reset();
	SetupFloor();

	// プレイヤー位置
	Vector3 pos = { floorManager_->GetStartPos().x, 0, floorManager_->GetStartPos().y };
	player_->SetTransform({ { 1,1,1 }, { 0,0,0 }, pos });
	isLoaded_ = false;
}

void GameScene::LoadSound() {
	auto& ctx = GameContext::GetInstance();
	auto& audio = ctx.Audio();

	audio.SoundLoad(L"Resources/Sounds/SE/explosion.mp3");
	audio.SoundLoad(L"Resources/Sounds/SE/shoot.mp3");
	audio.SoundLoad(L"Resources/Sounds/SE/fire.mp3");
	audio.SoundLoad(L"Resources/Sounds/SE/floorClear.mp3");
	audio.SoundLoad(L"Resources/Sounds/SE/fall.mp3");
	audio.SoundLoad(L"Resources/Sounds/SE/warp.mp3");
	audio.SoundLoad(L"Resources/Sounds/SE/hit.mp3");
}

void GameScene::SpawnForDebug() {
#ifdef USE_IMGUI
	// 一覧は読み込まれているデータから作る
	ImGui::Begin("Weapon");
	ImGui::DragFloat3("cameraPos", &camera_->transform_.translate.x, 0.5f);

	ImGui::SeparatorText("武器(プレイヤーの足元に出す)");
	ImGui::PushID("weapon");
	for (const std::string& name : weaponManager_->GetWeaponNames()) {
		if (ImGui::Button(name.c_str())) {
			itemManager_->SetSpawn(player_->GetTransform().translate, name);
		}
	}
	ImGui::PopID();

	ImGui::SeparatorText("敵(プレイヤーの近くに出す)");
	ImGui::PushID("enemy");
	for (const std::string& name : enemyManager_->GetEnemyNames()) {
		if (ImGui::Button(name.c_str())) {
			enemyManager_->RequestSpawn(GetDebugEnemySpawnPos(), weaponManager_.get(), name);
		}
	}
	ImGui::PopID();
	ImGui::End();

	// 乱数シード
	ImGui::Begin("Seed");
	{
		RunRandom& random = RunRandom::Get();
		ImGui::Text("今のシード: %u", random.GetSeed());
		if (ImGui::Button("今のシードをコピー")) {
			seedInput_ = random.GetSeed();
		}

		ImGui::InputScalar("シード", ImGuiDataType_U32, &seedInput_);
		if (ImGui::Button("このシードでリスタート") && pendingScene_.empty()) {
			random.SetNextSeed(seedInput_);
			pendingScene_ = "Game";
			isPause_ = false;
			fade_->StartFadeOut();
		}
		ImGui::SameLine();
		if (ImGui::Button("次のランに使う")) {
			random.SetNextSeed(seedInput_);
		}
		if (random.HasNextSeed()) {
			ImGui::TextDisabled("次のラン: シード指定あり");
			ImGui::SameLine();
			if (ImGui::SmallButton("解除")) { random.ClearNextSeed(); }
		}

		// 表示(動画撮影用)
		ImGui::SeparatorText("表示(F1で切り替え)");
		int mode = int(UISettings::CurrentMode());
		for (int i = 0; i < int(UISettings::Mode::Count); ++i) {
			if (i > 0) { ImGui::SameLine(); }
			ImGui::RadioButton(UISettings::ModeName(UISettings::Mode(i)), &mode, i);
		}
		UISettings::CurrentMode() = UISettings::Mode(mode);

		// プレイログ
		ImGui::SeparatorText("プレイログ");
		bool logEnabled = RunLogger::Get().IsEnabled();
		if (ImGui::Checkbox("ログを取る(次のランから)", &logEnabled)) {
			RunLogger::Get().SetEnabled(logEnabled);
		}
		const std::string& logPath = RunLogger::Get().GetFilePath();
		ImGui::TextWrapped("出力先: %s", logPath.empty() ? "(なし)" : logPath.c_str());
	}
	ImGui::End();
#endif
}

Vector3 GameScene::GetDebugEnemySpawnPos() const {
	// デバッグ出現する位置
	return player_->GetTransform().translate + Vector3{ 0.0f, 0.0f, 3.0f };
}

std::vector<Vector3> GameScene::GetBarrierPositions() {
	std::vector<Vector3> positions;
	for (SceneObject* obj : GetObjects()) {
		auto* model = dynamic_cast<InstancedModel*>(obj);
		if (!model || model->tag != "barrier") { continue; }
		for (const Transform& t : model->GetTransforms()) {
			positions.push_back(t.translate);
		}
	}
	return positions;
}
