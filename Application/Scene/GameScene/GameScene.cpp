#include "GameScene.h"
#include "Sound/SePlayer.h"
#include "Engine/SceneObject/Model/InstancedModel.h"
#include "Effect/HitStop/HitStop.h"
#include "RunStats/RunStats.h"
#include "RunRandom/RunRandom.h"
#include "UI/UISettings.h"
#include "UI/Icons/MenuInput.h"
#include "Map/FloorSetting.h"
#include "Data/RoomPlanSerializer.h"
#include "Objects/Item/Passive/PassiveCatalog.h"
#include "Objects/Item/ItemTagCatalog.h"
#include "CameraTuning.h"
#include "Tuning/TuningRegistry.h"
#include "Tuning/TuningParams.h"
#include "Sound/BgmPlayer.h"
#include "Sound/SoundSettings.h"
#include <numbers>

namespace {
	// カメラのプレイヤーからの位置
	constexpr Vector3 kCameraFollowOffset = { 0.0f, 30.0f, -19.0f };
	// 全員は入りきらないとき、注視点をプレイヤー側へ寄せる量を探す回数
	constexpr int kCameraFocusSearchSteps = 8;
	// 回避中のぼかしを重ねる回数
	constexpr int kDodgeBlurCount = 2;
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
	// 保存した音量を読み込む(最初の1回だけ。タイトルを通らずに始めたとき用)
	SoundSettings::Get();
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

	// すべての調整値(JSON から読み込み、ImGui の Tuning ウィンドウに出す)
	RegisterAllTuning();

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
	// 武器が置く範囲攻撃は、弾の管理を通して出す
	bulletManager_->SetDamageAreaManager(damageAreaManager_.get());

	// 敵
	enemyManager_ = std::make_unique<EnemyManager>(floorManager_.get());
	StatusIconUI::Preload();

	// 武器マネージャー
	weaponManager_ = std::make_unique<WeaponManager>();
	weaponManager_->Initialize();

	// 武器アイコン(UIより先に作る。武器データにある武器は、開始直後から1フレームに1つずつ描いておく)
	weaponIcons_ = std::make_unique<WeaponIcons>();
	weaponIcons_->Prepare(*weaponManager_);

	// アイテムマネージャー
	itemManager_ = std::make_unique<ItemManager>();
	itemManager_->Initialize(weaponManager_.get(), enemyManager_.get(), bulletManager_.get(), floorManager_.get());

	// マップ判定
	mapCheck_ = std::make_unique<MapCheck>(mapTile_->GetMap(), mapTile_->GetTileSize());
	// 武器が範囲攻撃を置くときに、壁を調べる
	bulletManager_->SetMapCheck(mapCheck_.get());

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

	// チュートリアル(部屋に入るたびに Enter で始める・止める。SetupFloor より前)
	tutorial_ = std::make_unique<TutorialManager>();
	tutorialUI_ = std::make_unique<TutorialUI>();
	tutorialSkipRequested_ = false;

	mapTile_->UpdateMapChange(enableEditMode_);
	Reset();

	// マップ生成より後
	SetupFloor();
	RunStats::Get().EnterRoom(floorManager_->GetCurrentType(), floorManager_->GetCurrentDepth(), floorManager_->GetMaxDepth());
	RunLogger::Get().EnterRoom(MakeLogSnapshot(), -1);

	isLoaded_ = false;

	player_->Update(camera_.get(), bulletManager_.get());

	// UI描画システム
	uiDrawer_ = std::make_unique<UIDrawer>(player_.get(), floorManager_.get(), itemManager_.get(), enemyManager_.get());

	// ボスのカットイン
	bossCutIn_ = std::make_unique<BossCutIn>();

	// 買ったパッシブを選ぶ画面
	passiveSelect_ = std::make_unique<PassiveSelectUI>();

	// ポーズメニュー
	pauseMenu_ = std::make_unique<PauseMenu>(player_.get(), floorManager_.get());

	// エディタ
	spawnEditor_ = std::make_unique<SpawnRateEditor>();
	enemyEditor_ = std::make_unique<EnemyEditor>();
	weaponEditor_ = std::make_unique<WeaponEditor>();
	floorEditor_ = std::make_unique<FloorEditor>();
	passiveEditor_ = std::make_unique<PassiveEditor>();
	attackEditor_ = std::make_unique<AttackEditor>();
	attackTester_ = std::make_unique<AttackTester>();
	attackEditor_->SetTester(attackTester_.get());
	itemTagEditor_ = std::make_unique<ItemTagEditor>();

	Update();

	weaponEditor_->SetOnApplied([this] { weaponManager_->Reload(); });
	enemyEditor_->SetOnApplied([this] { enemyManager_->ReloadEnemyData(); });
	floorEditor_->SetOnApplied([this] { floorManager_->ReloadConfig(); });
	floorEditor_->SetOnRegenerate([this] { regenerateFloorRequested_ = true; });
	passiveEditor_->SetOnApplied([this] { reloadPassivesRequested_ = true; });
	attackEditor_->SetOnApplied([this] { enemyManager_->ReloadEnemyData(); }); // 攻撃も一緒に読み直す
	attackEditor_->SetOnAttackRenamed([this](const std::string& oldName, const std::string& newName) { enemyEditor_->RenameAttack(oldName, newName); });
	attackEditor_->SetEnemyNames([this] { return enemyManager_->GetEnemyNames(); });
	enemyEditor_->SetOnEnemyRenamed([this](const std::string& oldName, const std::string& newName) { attackEditor_->RenameEnemy(oldName, newName); });
	itemTagEditor_->SetFindUsers([this](const std::string& tagKey) {
		std::vector<std::string> users = weaponEditor_->FindTagUsers(tagKey);
		for (std::string& name : passiveEditor_->FindTagUsers(tagKey)) { users.push_back(std::move(name)); }
		return users;
		});
	itemTagEditor_->SetOnSaved([this](const ItemTagChanges& changes) {
		ItemTagCatalog::Reload();
		weaponEditor_->ReplaceTags(changes);
		passiveEditor_->ReplaceTags(changes);
		weaponManager_->Reload();
		reloadPassivesRequested_ = true;
		});

	// エディタの「出す」ボタン(保存して出す場合も、保存で再読み込みされた後に呼ばれる)
	weaponEditor_->SetOnSpawn([this](const std::string& name) {
		itemManager_->SetSpawn(player_->GetTransform().translate, name);
		});
	passiveEditor_->SetOnSpawn([this](const std::string& key) {
		itemManager_->SetPassiveSpawn(player_->GetTransform().translate, key);
		});
	enemyEditor_->SetOnSpawn([this](const std::string& name, float hpRate) {
		enemyManager_->RequestSpawn(GetDebugEnemySpawnPos(), name, false, hpRate);
		});
}

void GameScene::Update() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();
	auto& scene = ctx.Scene();

	// UIの表示切り替え(動画撮影用)
	if (input.keyboard.IsTrigger(DIK_F1)) {
		UISettings::Cycle();
	}

	// BGM(部屋に合わせて切り替え、フェードを進める)
	UpdateBgm();

	// パッシブエディタ(保存した内容を、持っているもの・落ちているものにも反映する)
	passiveEditor_->Update();
	if (reloadPassivesRequested_) {
		reloadPassivesRequested_ = false;
		PassiveCatalog::Reload();
		player_->RefreshPassives();
		itemManager_->RefreshPassives();
		passiveSelect_->RefreshPassives();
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

			} else if (bossCutIn_->IsActive()) {
				// カットイン中はゲームを止める(描画は続く)
				bossCutIn_->Update(ctx.GetDeltatime());
			} else if (passiveSelect_->IsActive()) {
				// 買ったパッシブを選ぶ間もゲームを止める
				if (auto passive = passiveSelect_->Update(ctx.GetDeltatime())) {
					itemManager_->GivePassive(player_.get(), std::move(passive));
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
						// パッシブを買った直後は、選び終わるまで移動しない
						if (itemManager_->HasPassiveOffer()) { break; }
						if (CheckCollision(ToXZ(player_->GetTransform().translate), connector.collider)) {
							// 最後の部屋(ボス)の出口(つながる部屋がない)に入ったらクリア
							bool toGoal = connector.connectedRoom == nullptr;
							if (toGoal) {
								if (!isBossExited_) {
									SePlayer::Play(L"Resources/Sounds/SE/warp.mp3");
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

				// カメラ(プレイヤーと敵が全員映るように)
				UpdateBattleCamera(ctx.GetDeltatime(), snapCamera_);
				snapCamera_ = false;

				// 敵
				if (!enableEditMode_) {
					enemyManager_->Update(mapCheck_.get(), player_.get(), bulletManager_.get(), itemManager_.get());
					mapCheck_->SetRoomState(floorManager_->GetCurrentRoomState());
				}
				// 攻撃エディタの試し撃ち
				attackTester_->Update(ctx.GetDeltatime(), ToXZ(player_->GetTransform().translate), bulletManager_.get());

				// 弾の処理
				std::vector<BulletTarget> bulletTargets; // 追尾する弾が狙える敵
				for (const Enemy* enemy : enemyManager_->GetEnemies()) {
					if (!enemy->IsDead() && enemy->IsCollidable()) { bulletTargets.push_back({ enemy, ToXZ(enemy->GetTransform().translate) }); }
				}
				bulletManager_->Update(mapCheck_.get(), effectManager_.get(), damageAreaManager_.get(), ToXZ(player_->GetTransform().translate), bulletTargets);

				// ダメージエリア処理
				damageAreaManager_->Update(effectManager_.get());

				// 衝突判定
				collisionSystem_->Update(player_.get(), mapCheck_.get());

				// アイテム
				itemManager_->Update(player_.get(), floorManager_->GetCurrentRoomState());

				// チュートリアルの進み具合(区切りのゲートを開けるので、マップを作り直す前)
				if (tutorialSkipRequested_) {
					tutorialSkipRequested_ = false;
					tutorial_->Skip(player_.get(), enemyManager_.get(), effectManager_.get());
				}
				tutorial_->Update(player_.get(), enemyManager_.get(), effectManager_.get(), ctx.GetDeltatime());
				tutorialUI_->Update(*tutorial_, ctx.GetDeltatime());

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

				if (!player_->IsDead()) { StartBossCutIn(); }

				// パッシブを買ったら、選ぶ画面を出す
				if (itemManager_->HasPassiveOffer()) { passiveSelect_->Open(itemManager_->TakePassiveOffer()); }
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
				enemyManager_->Load(randomSettings_.get(), *mapTile_);
				// チュートリアル部屋の床の武器・ダミーの敵(読み込みで消えるので、その後に置く)
				tutorial_->PlaceRoomObjects(itemManager_.get(), enemyManager_.get());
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

	// まだ描いていない武器アイコンを描く(レンダーテクスチャへ。1フレームに1つ)
	// レンダーテクスチャのカメラは1フレームに1つなので、カットイン中はカットインだけ描く
	if (bossCutIn_->IsActive()) {
		bossCutIn_->RenderModel();
	} else {
		weaponIcons_->BakePending();
	}

	if (fade_->GetPhase() != FadePhase::None) {
		render.AddPostEffect(PostEffectType::RadialBlur);
	}

	// 回避中のぼかし。ゲームが止まる画面(リザルト・ポーズなど)では回避中のまま止まるので、掛けない
	const bool isGameStopped = phase_ != Phase::GAME || enableEditMode_ || isPause_ || bossCutIn_->IsActive() || passiveSelect_->IsActive();
	if (!isGameStopped && player_->IsDodging()) {
		for (int i = 0; i < kDodgeBlurCount; ++i) {
			render.AddPostEffect(PostEffectType::BoxFilter5x5);
			render.AddPostEffect(PostEffectType::GaussianFilter3x3);
		}
	}

	// 霧の基準点をプレイヤーに合わせ、霧を流す
	EnvironmentSettings& environment = light.GetEnvironment();
	environment.fogCenter = player_->GetTransform().translate;
	environment.time += ctx.GetDeltatime();

	// 不透明描画
	BaseScene::DrawOpaqueObjects();
	player_->Draw(camera_.get());
	enemyManager_->Draw();
	itemManager_->Draw();

	// 霧背景
	render.DrawSkybox(skybox_.get());

	// アウトライン用マスク
	if (phase_ != Phase::RESULT) {
		render.BeginPass(RenderPass::OutlineMask);
		player_->DrawOutline();
		enemyManager_->DrawOutline();
		itemManager_->DrawOutline();
		BaseScene::DrawOutline();
		render.BeginPass(RenderPass::Scene);
	}

	// 透明描画
	BaseScene::DrawTransparentObjects();
	player_->DrawTransparent();
	enemyManager_->DrawTransparent();
	attackTester_->DrawTransparent();
	damageAreaManager_->Draw(); // 範囲攻撃の予告(床の輪なので弾より先)
	itemManager_->DrawBillboards(); // 弾は奥行きを書き込まないので、先に描かないと手前の弾を隠してしまう
	bulletManager_->Draw();
	itemManager_->DrawTransparent();
	effectManager_->Draw(camera_.get());

	// UI
	if (!enableEditMode_ && phase_ == Phase::GAME && !isPause_ && !bossCutIn_->IsActive() && UISettings::ShowUI()) {
		// 頭上の状態異常(ほかのUIより奥)
		enemyManager_->DrawStatusUI();
		player_->DrawStatusUI();
		uiDrawer_->Draw();
		tutorialUI_->Draw();
	}

	// ボスのカットイン
	bossCutIn_->Draw();

	// 買ったパッシブを選ぶ画面
	if (!enableEditMode_ && phase_ == Phase::GAME) { passiveSelect_->Draw(); }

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
	passiveEditor_->Draw();
	weaponEditor_->Draw();
	itemTagEditor_->Draw();
	weaponIcons_->DrawImGui();

	// チュートリアルの進み具合(チュートリアル部屋にいるときだけ)
	if (tutorial_->IsActive()) {
		ImGui::Begin("Tutorial");
		const TutorialStage stage = tutorial_->GetStage();
		ImGui::Text("段階: %d / %d  %s", int(stage) + 1, int(TutorialStage::Count), TutorialManager::StageLabel(stage));
		ImGui::BeginDisabled(stage == TutorialStage::Clear);
		if (ImGui::Button("この段階を飛ばす")) { tutorialSkipRequested_ = true; }
		ImGui::EndDisabled();
		ImGui::End();
	}

	// モデル補正をプレイヤーが持っている武器に反映
	{
		std::string name;
		WeaponModelOffset offset;
		if (weaponEditor_->GetEditingModelOffset(name, offset)) {
			for (Weapon* weapon : { player_->GetWeapon(), player_->GetSubWeapon() }) {
				if (weapon && weapon->GetData().name == name) { weapon->SetModelOffset(offset); }
			}
		}
	}
	enemyEditor_->Draw();
	attackEditor_->Draw();
#endif
}

void GameScene::Reset() {
	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();

	scene.Reset();
	enemyManager_->Reset();
	itemManager_->Reset();
	bulletManager_->Reset();
	damageAreaManager_->Reset();
	if (attackTester_) { attackTester_->Stop(); }
	if (bossCutIn_) { bossCutIn_->Stop(); }
	if (passiveSelect_) { passiveSelect_->Close(); }
	player_->Stop();

	// プレイヤー位置
	Vector3 pos = { floorManager_->GetStartPos().x, 0, floorManager_->GetStartPos().y };
	player_->SetTransform({ { 1,1,1 }, { 0,0,0 }, pos });

	isLoaded_ = false;
	mapCheck_->Reset(mapTile_->GetMap(), mapTile_->GetTileSize());

	// 部屋が変わったので、カメラは前の部屋から動かしてこない
	snapCamera_ = true;
}

void GameScene::UpdateBattleCamera(float deltaTime, bool snap) {
	const CameraTuning& tuning = CameraTuning::Get();
	const Vector3 playerPos = player_->GetTransform().translate;

	// 映したい点(キャラの前後左右に、半径と余裕を足した4点)
	auto addCharacter = [&tuning](const Vector3& pos, float radius, std::vector<Vector3>& out) {
		const float r = radius + tuning.characterPadding;
		out.push_back(pos + Vector3{ r, 0.0f, 0.0f });
		out.push_back(pos + Vector3{ -r, 0.0f, 0.0f });
		out.push_back(pos + Vector3{ 0.0f, 0.0f, r });
		out.push_back(pos + Vector3{ 0.0f, 0.0f, -r });
		};
	std::vector<Vector3> playerPoints;
	addCharacter(playerPos, player_->GetRadius(), playerPoints);
	std::vector<Vector3> points = playerPoints;
	for (Enemy* enemy : enemyManager_->GetEnemies()) {
		if (enemy->IsDead()) { continue; }
		addCharacter(enemy->GetTransform().translate, enemy->GetRadius(), points);
	}

	// 注視点: 全員が入る範囲の真ん中(高さはプレイヤーに合わせる)
	Vector3 minPos = points[0];
	Vector3 maxPos = points[0];
	for (const Vector3& p : points) {
		minPos.x = (std::min)(minPos.x, p.x);
		minPos.z = (std::min)(minPos.z, p.z);
		maxPos.x = (std::max)(maxPos.x, p.x);
		maxPos.z = (std::max)(maxPos.z, p.z);
	}
	Vector3 focus = { (minPos.x + maxPos.x) * 0.5f, playerPos.y, (minPos.z + maxPos.z) * 0.5f };
	float scale = CalcRequiredCameraScale(focus, points);

	if (scale > tuning.maxScale) {
		// 引ききっても全員は入らないので、プレイヤーは必ず映るよう、注視点をプレイヤー側へ寄せる(寄せ方は二分探索)
		scale = tuning.maxScale;
		const Vector3 center = focus;
		float low = 0.0f;
		float high = 1.0f;
		for (int i = 0; i < kCameraFocusSearchSteps; ++i) {
			const float mid = (low + high) * 0.5f;
			if (CalcRequiredCameraScale(center + (playerPos - center) * mid, playerPoints) <= scale) {
				high = mid;
			} else {
				low = mid;
			}
		}
		focus = center + (playerPos - center) * high;
	}
	// 通常の距離より寄らない(プレイヤーだけのときは今までと同じ見え方)
	scale = (std::max)(scale, 1.0f);

	if (snap) {
		cameraFocus_ = focus;
		cameraScale_ = scale;
	} else {
		// 目標へなめらかに近づける(フレームレートによらない形)
		const float followRate = 1.0f - std::exp(-tuning.followSpeed * deltaTime);
		cameraFocus_ = cameraFocus_ + (focus - cameraFocus_) * followRate;
		const float zoomSpeed = scale > cameraScale_ ? tuning.zoomOutSpeed : tuning.zoomInSpeed;
		cameraScale_ += (scale - cameraScale_) * (1.0f - std::exp(-zoomSpeed * deltaTime));
	}

	camera_->transform_.translate = cameraFocus_ + kCameraFollowOffset * cameraScale_;
}

float GameScene::CalcRequiredCameraScale(const Vector3& focus, const std::vector<Vector3>& points) const {
	const CameraTuning& tuning = CameraTuning::Get();

	// カメラの向き(X軸回りに傾けて見下ろしている)
	const float pitch = camera_->transform_.rotate.x;
	const Vector3 right = { 1.0f, 0.0f, 0.0f };
	const Vector3 up = { 0.0f, std::cos(pitch), std::sin(pitch) };
	const Vector3 forward = { 0.0f, -std::sin(pitch), std::cos(pitch) };

	// 余白を除いた、画面の端までの傾き(奥行き1あたりの幅)
	const Vector2 windowSize = GameContext::GetInstance().GetWindowSize();
	const float tanY = std::tan(Camera::kFovY * 0.5f) * tuning.screenMarginY;
	const float tanX = std::tan(Camera::kFovY * 0.5f) * (windowSize.x / windowSize.y) * tuning.screenMarginX;

	// カメラの位置は focus + offset * scale。点 p はカメラから見て
	//   横 = a.x - scale * o.x、縦 = a.y - scale * o.y、奥行き = a.z + scale * depth   (a = p - focus を各軸に分けたもの)
	// になるので、|横| <= 奥行き * tanX、|縦| <= 奥行き * tanY を満たす scale の下限を、符号ごとに求める
	const float offsetRight = Dot(kCameraFollowOffset, right);
	const float offsetUp = Dot(kCameraFollowOffset, up);
	const float depth = -Dot(kCameraFollowOffset, forward);

	float required = 0.0f;
	auto check = [&required, depth](float a, float offset, float az, float tanHalf) {
		for (float sign : { 1.0f, -1.0f }) {
			const float denominator = depth * tanHalf + sign * offset;
			if (denominator <= 0.0f) { continue; }
			required = (std::max)(required, (sign * a - az * tanHalf) / denominator);
		}
		};
	for (const Vector3& p : points) {
		const Vector3 a = p - focus;
		const float az = Dot(a, forward);
		check(Dot(a, right), offsetRight, az, tanX);
		check(Dot(a, up), offsetUp, az, tanY);
	}
	return required;
}

void GameScene::MoveToNextRoom(Direction direction) {
	// ログ: 部屋を出る(持っている武器なども記録)
	RunLogger::Get().ExitRoom(MakeLogSnapshot());

	Reset();
	fade_->StartFadeIn();

	// 部屋ごとの乱数を用意する(部屋の読み込みより前)
	RunRandom::Get().EnterRoom(floorManager_->GetCurrentDepth() + 1, int(direction));

	// 次の部屋ロード
	floorManager_->LoadNextRoom(direction);
	tutorial_->Enter(floorManager_->GetCurrentType() == RoomType::Tutorial, player_.get(), enemyManager_.get());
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
	// 最初の部屋の乱数を用意する
	RunRandom::Get().EnterRoom(0, 0);
	floorManager_->Initialize();

	// 予定ファイルの内容を反映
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

	// 最初の部屋はチュートリアルではないので止める
	tutorial_->Enter(floorManager_->GetCurrentType() == RoomType::Tutorial, player_.get(), enemyManager_.get());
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
	audio.SoundLoad(L"Resources/Sounds/SE/money.mp3");
	audio.SoundLoad(L"Resources/Sounds/SE/press.mp3");	// チュートリアルの段階を終えたとき
}

void GameScene::StartBossCutIn() {
	const Enemy* boss = enemyManager_->TakeBossIntro();
	if (!boss) { return; }
	bossCutIn_->Start({
		.name = boss->GetDisplayName(),
		.title = boss->GetTitle(),
		.model = enemyManager_->CreateDisplayModel(boss->GetLogName()),
		.radius = boss->GetRadius(),
		});
}

void GameScene::UpdateBgm() {
	auto& bgm = BgmPlayer::Get();
	if (floorManager_->GetCurrentType() == RoomType::Boss) {
		// ボスがいる間だけボスのBGM
		bgm.Play(enemyManager_->GetEnemies().empty() ? BgmPlayer::kSilence : BgmPlayer::kBossBgm, 0.35f);
	} else {
		// それ以外はタイトルと同じBGM
		bgm.Play(BgmPlayer::kMainBgm);
	}
	bgm.Update();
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
			enemyManager_->RequestSpawn(GetDebugEnemySpawnPos(), name);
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
