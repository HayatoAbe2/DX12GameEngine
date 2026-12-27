#pragma once
#include "Engine/Scene/BaseScene/BaseScene.h"

#include "Result/Result.h"
#include "UI/PauseMenu/PauseMenu.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Character/Enemy/EnemyManager/EnemyManager.h"
#include "Objects/Bullet/BulletManager.h"
#include "Objects/Attack/AttackTester.h"
#include "Effect/EffectManager.h"
#include "Map/MapTile.h"
#include "Map/MapCheck.h"
#include "Objects/Weapon/WeaponManager/WeaponManager.h"
#include "Objects/Item/ItemManager.h"
#include "CollisionSystem/CollisionSystem.h"
#include "UI/UIDrawer/UIDrawer.h"
#include "UI/BossCutIn/BossCutIn.h"
#include "UI/PassiveSelect/PassiveSelectUI.h"
#include "Map/FloorManager/FloorManager.h"
#include "Fade/Fade.h"
#include "RandomSettings/RandomSettings.h"
#include "RunLogger/RunLogger.h"
#include "Tutorial/TutorialManager.h"
#include "UI/Tutorial/TutorialUI.h"

#include "Editor/SpawnRateEditor/SpawnRateEditor.h"
#include <Editor/EnemyEditor/EnemyEditor.h>
#include <Editor/WeaponEditor/WeaponEditor.h>
#include "Editor/FloorEditor/FloorEditor.h"
#include "Editor/PassiveEditor/PassiveEditor.h"
#include "Editor/AttackEditor/AttackEditor.h"
#include "Editor/ItemTagEditor/ItemTagEditor.h"

// ゲームシーン
class GameScene final : public BaseScene {
public:

	~GameScene() override;

	// 初期化
	void Initialize() override;

	// 更新
	void Update() override;

	// 描画
	void Draw() override;

	// リセット
	void Reset();

	// 次の部屋に移動
	void MoveToNextRoom(Direction direction);

	// フロアを作る(設定を読み直し、最初の部屋と、その次の部屋の内容まで用意する)
	void SetupFloor();
	// 今の進行を捨てて、フロアを作り直す(フロアエディタから)
	void RegenerateFloor();

private:
	void LoadSound();
	// ボスが出現し終わっていたら、登場のカットインを始める
	void StartBossCutIn();
	// 部屋に合わせてBGMを切り替える(毎フレーム)
	void UpdateBgm();
	void SpawnForDebug(); // デバッグ用の武器・敵の出現(読み込まれているデータの一覧から作る)
	Vector3 GetDebugEnemySpawnPos() const; // 敵を出す位置(プレイヤーの近く)
	RunLogger::Snapshot MakeLogSnapshot() const; // ログ用の今の状態
	std::vector<Vector3> GetBarrierPositions(); // 戦闘バリアの各タイルの位置
	// プレイヤーと生きている敵が全員映るよう、カメラの注視点と引き具合を決める(snap: なめらかにせず即座に合わせる)
	void UpdateBattleCamera(float deltaTime, bool snap);
	// focus を見て倍率 scale(1で通常の距離)のとき、points がすべて画面の余白の内側に入るのに必要な倍率
	float CalcRequiredCameraScale(const Vector3& focus, const std::vector<Vector3>& points) const;

	enum class Phase {
		GAME,
		RESULT
	};
	Phase phase_ = Phase::GAME;
	std::unique_ptr<Result> result_;

	// ポーズメニュー
	std::unique_ptr<PauseMenu> pauseMenu_;
	// ポーズメニューで選んだ移動先(フェードアウト後に移る)
	std::string pendingScene_;
	// ランの記録を始めたか(次のフロアで Initialize し直しても記録を続ける)
	bool isRunStarted_ = false;

	std::shared_ptr<Texture> skybox_ = nullptr;

	// プレイヤー
	std::unique_ptr<Player> player_ = nullptr;

	// 敵
	std::unique_ptr<EnemyManager> enemyManager_ = nullptr;

	// 弾
	std::unique_ptr<BulletManager> bulletManager_ = nullptr;

	// ダメージエリア
	std::unique_ptr<DamageAreaManager> damageAreaManager_ = nullptr;

	// エフェクト
	std::unique_ptr<EffectManager> effectManager_ = nullptr;

	// マップ
	std::unique_ptr<MapTile> mapTile_ = nullptr;

	// マップ判定
	std::unique_ptr<MapCheck> mapCheck_ = nullptr;

	// 武器マネージャー
	std::unique_ptr<WeaponManager> weaponManager_ = nullptr;

	// 武器アイコン(モデルを横から描いたもの。UIから WeaponIcons::Get() で使う)
	std::unique_ptr<WeaponIcons> weaponIcons_ = nullptr;

	// アイテムマネージャー
	std::unique_ptr<ItemManager> itemManager_ = nullptr;

	// 当たり判定
	std::unique_ptr<CollisionSystem> collisionSystem_ = nullptr;

	// 確率設定
	std::unique_ptr<RandomSettings> randomSettings_ = nullptr;

	// UI
	std::unique_ptr<UIDrawer> uiDrawer_ = nullptr;
	// ボスの登場のカットイン(出ている間はゲームを止める)
	std::unique_ptr<BossCutIn> bossCutIn_ = nullptr;
	// 買ったパッシブを選ぶ画面(出ている間はゲームを止める)
	std::unique_ptr<PassiveSelectUI> passiveSelect_ = nullptr;

	// カメラ
	std::unique_ptr<Camera> camera_ = nullptr;
	// 戦闘カメラの今の注視点と引き具合(目標へなめらかに近づける)
	Vector3 cameraFocus_{};
	float cameraScale_ = 1.0f;
	bool snapCamera_ = true; // 次の更新で目標へ即座に合わせる(部屋に入ったとき)

	// デバッグカメラ
	std::unique_ptr <DebugCamera> debugCamera_ = nullptr;

	// ポーズ
	bool isPause_ = false;

	// 前フレームの部屋の状態(バリアの出現・消滅エフェクト用)
	RoomState prevRoomState_ = RoomState::Entered;

	bool isLoaded_ = false;

	// フロア
	std::unique_ptr<FloorManager> floorManager_;
	bool isRoomMoving_ = false;
	// デバッグ: 入力中のシード
	uint32_t seedInput_ = 0;
	// ボス部屋を出た(フェード後にクリアのリザルトへ)
	bool isBossExited_ = false;
	Direction nextDirection_;

	// チュートリアル部屋の進み具合
	std::unique_ptr<TutorialManager> tutorial_ = nullptr;
	// チュートリアルの説明(画面の上に固定して出す)
	std::unique_ptr<TutorialUI> tutorialUI_ = nullptr;
	// デバッグ: 今の段階を飛ばす(ImGui の描画中ではなく、次の更新で行う)
	bool tutorialSkipRequested_ = false;

	// フェード
	std::unique_ptr<Fade> fade_ = nullptr;

	// エディタ
	std::unique_ptr<SpawnRateEditor> spawnEditor_ = nullptr;
	std::unique_ptr<EnemyEditor> enemyEditor_ = nullptr;
	std::unique_ptr<WeaponEditor> weaponEditor_ = nullptr;
	std::unique_ptr<FloorEditor> floorEditor_ = nullptr;
	std::unique_ptr<PassiveEditor> passiveEditor_ = nullptr;
	std::unique_ptr<AttackEditor> attackEditor_ = nullptr;
	std::unique_ptr<ItemTagEditor> itemTagEditor_ = nullptr;
	// 攻撃エディタの試し撃ち
	std::unique_ptr<AttackTester> attackTester_ = nullptr;

	// パッシブエディタからの読み直し要求(描画の途中で画像を読み込まないよう、次の更新で行う)
	bool reloadPassivesRequested_ = false;

	// フロアエディタからの作り直し要求(描画の途中で生成しないよう、次の更新で行う)
	bool regenerateFloorRequested_ = false;
};
