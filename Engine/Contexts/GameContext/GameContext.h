#pragma once
#include "Engine/Contexts/AssetContext/AssetContext.h"
#include "Engine/Contexts/AudioContext/AudioContext.h"
#include "Engine/Contexts/InputContext/InputContext.h"
#include "Engine/Contexts/LightContext/LightContext.h"
#include "Engine/Contexts/RenderContext/RenderContext.h"
#include "Engine/Contexts/SceneContext/SceneContext.h"
#include "Engine/App/WindowConfig.h"
#include <random>
#include <memory>

class Renderer;
class AudioSystem;
class InputSystem;
class AssetManager;
class LightManager;
class FixFPS;

// 各Contextのまとめ役
class GameContext {
public:
	static GameContext& GetInstance() {
		assert(instance);
		return *instance;
	}

	// 最初にセットする。仮に複数要る場合これで変更
	static void Set(GameContext* context) {
		instance = context;
	}

	// コンストラクタ
	GameContext(Renderer* renderer, AudioSystem* audio, InputSystem* input, AssetManager* assetManager, LightManager* lightManager, SceneManager* sceneManager, SceneEditor* sceneEditor, FixFPS* fixFps);

	// モデルなどの読み込み
	AssetContext& Asset() { return *asset_; }

	// 音声再生
	AudioContext& Audio() { return *audio_; }

	// 入力
	InputContext& Input() { return *input_; }

	// ライト管理
	LightContext& Light() { return *light_; }

	// 描画
	RenderContext& Render() { return *render_; }

	// シーン管理
	SceneContext& Scene() { return *scene_; }

	///
	/// ウィンドウ情報
	///

	Vector2 GetWindowSize() const;
	// シーンが映っている範囲の左上(ウィンドウのクライアント座標。ImGuiなしなら 0,0)。GetWindowSize と合わせて、マウス位置をシーン上の位置に直すのに使う
	Vector2 GetSceneOrigin() const;
	// 実際のクライアント領域の大きさ(ピクセル)
	Vector2 GetRenderWindowSize() const;

	///
	/// UI座標(WindowConfig::kSize = 1280x720 の仮想画面。ウィンドウの大きさに合わせて拡大・縮小される)
	///

	// UIの配置の基準になる大きさ(常に WindowConfig::kSize)
	Vector2 GetUISize() const { return WindowConfig::kSize; }
	// ウィンドウ全体が映っている範囲(UI座標)。画面全体を覆うときに使う(縦横比が違うときは kSize より広い)
	WindowConfig::UIRect GetUIVisibleRect() const;
	// マウスの位置(UI座標)
	Vector2 GetMouseUIPosition();
	// 正規化デバイス座標(-1~1) → UI座標
	Vector2 NdcToUI(const Vector2& ndc) const;

#ifdef USE_IMGUI
	bool IsSceneWindowHovered() const;
#endif

	///
	/// ウィンドウ情報
	///
	
	float GetDeltatime() const;

	/// 
	/// 乱数
	///

	int RandomInt(int min, int max);
	float RandomFloat(float min, float max);

private:
	inline static GameContext* instance = nullptr;

	std::unique_ptr<AssetContext> asset_ = nullptr;
	std::unique_ptr<AudioContext> audio_ = nullptr;
	std::unique_ptr<InputContext> input_ = nullptr;
	std::unique_ptr<LightContext> light_ = nullptr;
	std::unique_ptr<RenderContext> render_ = nullptr;
	std::unique_ptr<SceneContext> scene_ = nullptr;

	// deltatime取得
	FixFPS* fixFps_ = nullptr;;

	// ランダム関連
	std::random_device randomDevice_;
	std::mt19937 randomEngine_;

	// ウィンドウサイズ確認用
	HWND hwnd_;

	Renderer* renderer_ = nullptr;
};