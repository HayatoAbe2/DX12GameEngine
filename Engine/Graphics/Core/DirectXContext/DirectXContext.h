#pragma once
#include "Engine/Io/Logger/Logger.h"
#include "Engine/Graphics/Core/DeviceManager/DeviceManager.h"
#include "Engine/Graphics/GPUResource/BufferManager/BufferManager.h"
#include "Engine/Graphics/GPUResource/ConstantBufferManager/ConstantBufferManager.h"
#include "Engine/Graphics/Core/CommandListManager/CommandListManager.h"
#include "Engine/Graphics/Pipeline/RootSignatureManager/RootSignatureManager.h"
#include "Engine/Graphics/Pipeline/ShaderCompiler/ShaderCompiler.h"
#include "Engine/Graphics/GPUResource/RenderTargetManager/RenderTargetManager.h"
#include "Engine/Graphics/Core/DescriptorHeapManager/DescriptorHeapManager.h"
#include "Engine/Graphics/GPUResource/SRVManager/SRVManager.h"
#include "Engine/Graphics/Pipeline/PipelineStateManager/PipelineStateManager.h"
#include "Engine/Graphics/Pipeline/ShaderLibrary/ShaderLibrary.h"
#include "Engine/Graphics/Utility/FixFPS/FixFPS.h"
#include "Engine/Graphics/Debug/ImGuiManager/ImGuiManager.h"
#include "Engine/Graphics/Renderer/PostEffectType.h"
#include "Engine/Scene/Camera/Camera.h"

#include <wrl.h>
#include <dxgi1_6.h>
#include <algorithm>
#include <d3d12.h>
#include <dxcapi.h>

#include <vector>
#include <memory>

#include "externals/DirectXTex/DirectXTex.h"

class RenderTexture;

enum class RenderPass {
	Scene,
	OutlineMask,
};

class DirectXContext {
public:
	/// <summary>
	/// GPUが使い終わるまで解放を待つもの(フレーム終了時のGPU待機後に解放する)
	/// </summary>
	struct DeferredReleaseList {
		std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> resources;
		std::vector<uint32_t> rtvIndices;
		std::vector<uint32_t> dsvIndices;
	};

	/// <summary>
	/// 初期化
	/// </summary>
	void Initialize(HWND hwnd, Logger* logger);

	/// <summary>
	/// 解放処理(ループ終了後に行う)
	/// </summary>
	void Finalize();

	/// <summary>
	/// フレーム開始時の処理(描画開始時に行う)
	/// </summary>
	void BeginFrame();

	/// <summary>
	/// フレーム終了時の処理(描画終了時に行う)
	/// </summary>
	void EndFrame();

	/// <summary>
	/// 描画パスの切り替え
	/// </summary>
	/// <param name="pass">切り替え先のパス</param>
	/// <param name="clear">trueなら切り替え先をクリア(Scene:色と深度、OutlineMask:マスク)。フレーム開始時にクリア済みなので、通常はfalse</param>
	void BeginPass(RenderPass pass, bool clear = false);

	// 現在の描画パス
	RenderPass GetCurrentPass() const { return currentPass_; }

	/// <summary>
	/// 描画先をレンダーテクスチャに切り替える(EndRenderTextureまで、BeginPassによる切り替えは行わない)
	/// </summary>
	/// <param name="renderTexture">描画先</param>
	/// <param name="clear">trueなら色と深度をクリア</param>
	void BeginRenderTexture(RenderTexture* renderTexture, bool clear);

	/// <summary>
	/// レンダーテクスチャへの描画を終え、メイン画面の描画先(現在のパス)に戻す
	/// </summary>
	void EndRenderTexture();

	// レンダーテクスチャに描画中か
	bool IsRenderingToTexture() const { return activeRenderTexture_ != nullptr; }

	// 解放待ちリスト(レンダーテクスチャなどが、GPUの完了後に解放するために使う)
	std::weak_ptr<DeferredReleaseList> GetDeferredReleaseList() const { return deferredRelease_; }

	// このフレームでOutlineMaskパスを使ったか(使った後に描画するスプライトは、下のマスクを消す)
	bool IsOutlineMaskUsed() const { return outlineMaskUsed_; }

	// アクセサ
	RECT GetWindowRect() { return windowRect_; }
	DeviceManager* GetDeviceManager() { return deviceManager_.get(); }
	CommandListManager* GetCommandListManager() { return commandListManager_.get(); }
	DescriptorHeapManager* GetDescriptorHeapManager() { return descriptorHeapManager_.get(); }
	SRVManager* GetSRVManager() { return descriptorManager_.get(); }
	PipelineStateManager* GetPipelineStateManager() { return pipelineStateManager_.get(); }
	RootSignatureManager* GetRootSignatureManager() { return rootSignatureManager_.get(); }
	ShaderLibrary* GetShaderLibrary() { return shaderLibrary_.get(); }
	BufferManager* GetBufferManager() { return bufferManager_.get(); }
	ConstantBufferManager* GetConstantBufferManager() { return constantBufferManager_.get(); }
	FixFPS* GetFixFPS() { return fixFPS_.get(); }
	Vector2 GetSceneWindowSize() { return imGuiManager_->GetSceneWindowSize(); }
	Vector2 GetSceneImageOrigin() { return imGuiManager_->GetSceneImageOrigin(); }

	void AddPostEffect(PostEffectType type) { postEffects_.push_back(type); }
	// このフレームで指定のポストエフェクトをかける予定か
	bool HasPostEffect(PostEffectType type) const { return std::find(postEffects_.begin(), postEffects_.end(), type) != postEffects_.end(); }
	void SetDissolveMask(D3D12_GPU_DESCRIPTOR_HANDLE handle) {dissolveMaskHandle_ = handle;}
	void SetCamera(Camera* camera) { camera_ = camera; }

#ifdef USE_IMGUI
	bool GetSceneWindowHovered() { return imGuiManager_->IsSceneHovered(); }
	void SetGizmoCtx(const GizmoCtx& ctx) { imGuiManager_->SetGizmoCtx(ctx); }
#endif
private:
	struct PostBuffer {
		ID3D12Resource* resource;
		D3D12_CPU_DESCRIPTOR_HANDLE rtv;
		D3D12_GPU_DESCRIPTOR_HANDLE srv;
		D3D12_RESOURCE_STATES* state;
	};
	void ApplyPostEffect(PostEffectType type, const PostBuffer& src, const PostBuffer& dst);

	// 解放待ちリストの中身を解放する(GPUの完了待ち後に呼ぶ)
	void FlushDeferredRelease();

	// 描画の途中でコマンドリストが作り直されたときに、ヒープ・描画先・ビューポートを設定し直す
	void RestoreFrameState();

	// TransitionBarrier
	void Transition(ID3D12GraphicsCommandList* cmd, ID3D12Resource* resource, D3D12_RESOURCE_STATES& current, D3D12_RESOURCE_STATES next);

	/// <summary>
	/// SwapChain初期化
	/// </summary>
	void InitializeSwapChain(HWND hwnd);

	/// <summary>
	/// RenderTextureの生成
	/// </summary>
	Microsoft::WRL::ComPtr<ID3D12Resource> CreateRenderTextureResource();

	// ポストエフェクト書き込みTexture
	Microsoft::WRL::ComPtr<ID3D12Resource> CreatePostEffectResource();

	/// <summary>
	/// SceneView作成
	/// </summary>
	/// <returns></returns>
	Microsoft::WRL::ComPtr<ID3D12Resource> CreateSceneViewResource();

	/// <summary>
	/// アウトライン用マスクの作成
	/// </summary>
	Microsoft::WRL::ComPtr<ID3D12Resource> CreateOutlineMaskResource();

	/// <summary>
	/// Viewport,Scissor設定
	/// </summary>
	void SetViewportAndScissor();

	/// <summary>
	/// TextureResource作成
	/// </summary>
	Microsoft::WRL::ComPtr<ID3D12Resource> CreateDepthStencilTextureResource(const Microsoft::WRL::ComPtr<ID3D12Device>& device);

	// DXGIファクトリー
	Microsoft::WRL::ComPtr<IDXGIFactory7> dxgiFactory_ = nullptr;

	// デバイスマネージャー
	std::unique_ptr<DeviceManager> deviceManager_ = nullptr;

	// スワップチェーン
	Microsoft::WRL::ComPtr<IDXGISwapChain4> swapChain_ = nullptr;
	DXGI_SWAP_CHAIN_DESC1 swapChainDesc_{};

	UINT backBufferIndex_;

	// 深度ステンシルリソース
	Microsoft::WRL::ComPtr<ID3D12Resource> depthStencilResource_ = nullptr;
	uint32_t depthTextureSRVIndex_;

	// RenderTextureリソース
	std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, 2> renderTextureResource_{};
	std::array<uint32_t, 2> renderTextureSRVIndex_;

	// 遷移バリア
	D3D12_RESOURCE_BARRIER swapChainBarrier_ = {};
	std::array<D3D12_RESOURCE_BARRIER, 2> renderTextureBarrier_ = {};
	D3D12_RESOURCE_BARRIER sceneViewBarrier_ = {};
	D3D12_RESOURCE_BARRIER depthBarrier_ = {};

	// ビューポート
	D3D12_VIEWPORT viewport_ = {};

	// シザー矩形
	D3D12_RECT scissorRect_ = {};

	// ログクラス
	Logger* logger_;

	// シェーダーコンパイルクラス
	std::unique_ptr<ShaderCompiler> shaderCompiler_ = nullptr;

	// ディスクリプタヒープ管理クラス
	std::unique_ptr<DescriptorHeapManager> descriptorHeapManager_ = nullptr;

	// RTV設定など
	std::unique_ptr<RenderTargetManager> renderTargetManager_ = nullptr;

	// SRVマネージャー
	std::unique_ptr<SRVManager> descriptorManager_ = nullptr;

	// コマンド関連
	std::unique_ptr<CommandListManager> commandListManager_ = nullptr;

	// ルートシグネチャ管理クラス
	std::unique_ptr<RootSignatureManager> rootSignatureManager_ = nullptr;

	// パイプラインステート管理クラス
	std::unique_ptr<PipelineStateManager> pipelineStateManager_ = nullptr;

	// 追加シェーダー管理クラス(ゲームコードから登録したシェーダー)
	std::unique_ptr<ShaderLibrary> shaderLibrary_ = nullptr;

	// FPS固定クラス
	std::unique_ptr<FixFPS> fixFPS_ = nullptr;

	// ImGui管理クラス
	std::unique_ptr<ImGuiManager> imGuiManager_ = nullptr;

	// バッファ管理クラス
	std::unique_ptr<BufferManager> bufferManager_ = nullptr;
	std::unique_ptr<ConstantBufferManager> constantBufferManager_ = nullptr;

	// カメラ
	Camera* camera_ = nullptr;

	std::vector<PostEffectType> postEffects_;

	struct OutlineData {
		Matrix4x4 projectionInverse;
	};
	Microsoft::WRL::ComPtr<ID3D12Resource> outlineResource_;
	OutlineData* outlineData_ = nullptr;

	struct TimeData {
		float time;
		float padding[3];
	};
	Microsoft::WRL::ComPtr<ID3D12Resource> timeResource_;
	TimeData* timeData_ = nullptr;

	// 前フレームのウィンドウサイズ
	HWND hwnd_{};
	RECT windowRect_{};

	// デバッグでのシーン描画用
	Microsoft::WRL::ComPtr<ID3D12Resource> sceneViewResource_;
	uint32_t sceneViewSRVIndex_;
	uint32_t sceneViewRTVIndex_;
	D3D12_CPU_DESCRIPTOR_HANDLE sceneViewRTVHandle_;

	D3D12_GPU_DESCRIPTOR_HANDLE dissolveMaskHandle_{};

	// アウトライン用マスク(OutlineMaskパスで、キャラクターが映っている部分を1で描く)
	Microsoft::WRL::ComPtr<ID3D12Resource> outlineMaskResource_;
	uint32_t outlineMaskSRVIndex_;
	D3D12_RESOURCE_STATES outlineMaskState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

	// 現在の描画パス
	RenderPass currentPass_ = RenderPass::Scene;

	// このフレームでOutlineMaskパスを使ったか
	bool outlineMaskUsed_ = false;

	// 描画中のレンダーテクスチャ(なければメイン画面に描画)
	RenderTexture* activeRenderTexture_ = nullptr;

	// BeginFrameからEndFrameまでの間か
	bool inFrame_ = false;

	// 解放待ちリスト
	std::shared_ptr<DeferredReleaseList> deferredRelease_ = std::make_shared<DeferredReleaseList>();

	D3D12_RESOURCE_STATES renderTextureState_[2]{
		D3D12_RESOURCE_STATE_RENDER_TARGET,
		D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
	};
};

