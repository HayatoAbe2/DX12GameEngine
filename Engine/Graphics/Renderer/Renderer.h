#pragma once
#include "Engine/Scene/DebugCamera/DebugCamera.h"
#include "Engine/Graphics/GPUData/LightsForGPU.h"
#include "Engine/SceneObject/LightManager/LightManager.h"
#include "Engine/Graphics/GPUData/CameraForGPU.h"
#include "Engine/SceneObject/Model/Node.h"
#include "Engine/SceneObject/Model/Mesh.h"
#include "Engine/SceneObject/Primitive/Primitive.h"

#include "Engine/Graphics/Renderer/PostEffectType.h"
#include "Engine/Graphics/GPUData/TransformationMatrix.h"
#include "Engine/Graphics/Core/DirectXContext/DirectXContext.h"

#include <wrl.h>
#include <d3d12.h>
#include "Editor/SceneEditor/GizmoCtx.h"
#include "Engine/Graphics/SkinningSystem/SkinningSystem.h"
#include "Engine/Graphics/Renderer/ParticleCompute/ParticleCompute.h"
#include "Engine/Graphics/Text/TextRenderer.h"
#include "Engine/Graphics/GPUResource/RenderTexture/RenderTexture.h"
#include <memory>

class Model;
class InstancedModel;
class Sprite;
class Texture;
struct MaterialData;
class ParticleSystem;
class ConstantBufferManager;
class Camera;

class Renderer {
public:

	/// <summary>
	/// 初期化
	/// </summary>
	void Initialize(DirectXContext* dxContext);

	/// <summary>
	/// トランスフォーム更新
	/// </summary>
	void UpdateModelTransforms(Model* model);

	void UpdateSpriteTransform(Sprite* sprite);
	// UI(スプライト・文字)の正射影。UI座標(WindowConfig::kSize 基準)を、実際のウィンドウに合わせて拡大・縮小する
	Matrix4x4 UIProjection();

	/// <summary>
	/// モデル描画
	/// </summary>
	/// <param name="blendMode">ブレンドモード</param>
	/// <param name="shader">使用するシェーダー(無効なら標準のシェーダー)</param>
	void DrawModel(Model* model, LightManager* lightManager, BlendMode blendMode, ShaderHandle shader = {});

	/// <summary>
	/// インスタンスモデル描画
	/// </summary>
	/// <param name="model">複数インスタンスを持つモデル</param>
	/// <param name="blendMode">ブレンドモード</param>
	/// <param name="shader">使用するシェーダー(無効なら標準のシェーダー)</param>
	void DrawModelInstance(InstancedModel* model, LightManager* lightManager, BlendMode blendMode, ShaderHandle shader = {});

	void DrawParticles(ParticleSystem* particleSys, BlendMode blendMode);
	void DrawGPUParticle(ParticleSystem* particleSys, BlendMode blendMode);
	void DrawPrimitive(Primitive* primitive, BlendMode blendMode);
	void DrawSprite(Sprite* sprite, BlendMode blendMode);

	/// <summary>
	/// 文字列描画(UTF-8)。Win32のDrawTextマクロと衝突しないようDrawStringとしている
	/// </summary>
	/// <param name="pos">文字列の左上(px)</param>
	void DrawString(const std::string& utf8, const Vector2& pos, const TextStyle& style);
	// 文字列の大きさ(px)
	Vector2 MeasureString(const std::string& utf8, const TextStyle& style) { return textRenderer_->Measure(utf8, style); }

	// ノードごとに描画
	void DrawNode(Model* model, Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmdList, ModelNode* node, const Matrix4x4& parent);

	// メッシュを描画
	void DrawMesh(Model* model, const MeshData& mesh, const MeshRuntime& meshRuntim);

	// インスタンシング描画版
	void DrawNodeInstance(InstancedModel* model, Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmdList, ModelNode* node, const Matrix4x4& parentWorld);
	void DrawMeshInstance(InstancedModel* model, const MeshData& mesh);

	// Skybox描画
	// lightManagerの霧設定が有効なら、テクスチャの代わりに霧の背景を描く
	void DrawSkybox(Texture* texture, LightManager* lightManager = nullptr);

	// シェーダー登録(コンパイルとPSO作成を行うため、初期化時に1回だけ行う)
	ShaderHandle RegisterShader(const std::string& name, const ShaderDesc& desc) { return dxContext_->GetShaderLibrary()->Register(name, desc); }
	ShaderHandle FindShader(const std::string& name) { return dxContext_->GetShaderLibrary()->Find(name); }

	// ポストエフェクト設定
	void AddPostEffect(PostEffectType type) { dxContext_->AddPostEffect(type); }
	void SetDissolveMask(D3D12_GPU_DESCRIPTOR_HANDLE handle);

	// カメラセット
	void SetCamera(Camera* camera);
	Camera* GetCamera() { return camera_; }

	/// <summary>
	/// フレーム開始時の処理(描画開始時に行う)
	/// </summary>
	void BeginFrame();

	/// <summary>
	/// フレーム終了時の処理(描画終了時に行う)
	/// </summary>
	void EndFrame();

	// ImGuiシーンのサイズ
	Vector2 GetSceneWindowSize() { return dxContext_->GetSceneWindowSize(); }
	// ImGuiシーンの画像の左上(ウィンドウのクライアント座標)
	Vector2 GetSceneImageOrigin() { return dxContext_->GetSceneImageOrigin(); }

	// レンダーパス切り替え
	void BeginPass(RenderPass pass, bool clear) { dxContext_->BeginPass(pass, clear); }

	/// <summary>
	/// レンダーテクスチャの作成
	/// </summary>
	/// <param name="width">幅(px)</param>
	/// <param name="height">高さ(px)</param>
	/// <param name="clearColor">描画開始時にクリアする色</param>
	std::unique_ptr<RenderTexture> CreateRenderTexture(uint32_t width, uint32_t height, const Vector4& clearColor);

	/// <summary>
	/// レンダーテクスチャへの描画開始。EndRenderTextureまでのモデル描画は、指定のカメラとプレビュー用のライト(霧なし)で行う
	/// アウトラインのマスクやポストエフェクトはかからない。Skybox・GPUパーティクルは描画されない
	/// プレビュー用のカメラ位置・ライトは1フレームに1つなので、1フレームで描くレンダーテクスチャは同じカメラ・ライトになる
	/// </summary>
	/// <param name="renderTexture">描画先</param>
	/// <param name="camera">描画に使うカメラ(射影行列はrenderTexture->GetAspect()で作っておく)</param>
	/// <param name="clear">trueなら色と深度をクリア</param>
	void BeginRenderTexture(RenderTexture* renderTexture, Camera* camera, bool clear = true);

	// レンダーテクスチャへの描画終了(メイン画面の描画先とカメラに戻す)
	void EndRenderTexture();

	// レンダーテクスチャに描画中か
	bool IsRenderingToTexture() const { return dxContext_->IsRenderingToTexture(); }

	// プレビュー用の平行光源(レンダーテクスチャへの描画で使う)
	void SetPreviewDirectionalLight(const DirectionalLight& light) { previewLight_->directionalLight = light; }
	const DirectionalLight& GetPreviewDirectionalLight() const { return previewLight_->directionalLight; }

#ifdef USE_IMGUI
	bool GetSceneWindowHovered() { return dxContext_->GetSceneWindowHovered(); }
	void SetGizmoCtx(const GizmoCtx& ctx) { dxContext_->SetGizmoCtx(ctx); }
#endif
private:
	// インスタンス数がバッファに入らなくなっていたら、大きくして作り直す
	void EnsureInstanceCapacity(InstancedModel* model);
	static constexpr int kInstanceGrowRate = 2; // 作り直すときに容量を何倍にするか

	void InitializePlane();
	void InitializeRing();
	void InitializeCylinder();
	void InitializeLine();
	void InitializeSphere();
	void InitializeCircle();
	void InitializeSkybox();

	// Scene以外のパス(OutlineMaskなど)ではモデル以外を描画しないための確認(レンダーテクスチャに描画中はScene扱い)
	bool IsScenePass() { return IsRenderingToTexture() || dxContext_->GetCurrentPass() == RenderPass::Scene; }
	// OutlineMaskパスに描画中か(レンダーテクスチャに描画中は違う)
	bool IsOutlineMaskPass() { return !IsRenderingToTexture() && dxContext_->GetCurrentPass() == RenderPass::OutlineMask; }

	// 描画先に合わせて、カメラ位置を書き込んでCBVを返す(レンダーテクスチャに描画中はプレビュー用)
	D3D12_GPU_VIRTUAL_ADDRESS UpdateCameraCBV();
	// 描画先に合わせて、ライトを更新してCBVを返す(レンダーテクスチャに描画中はプレビュー用。lightManagerがなければダミー)
	D3D12_GPU_VIRTUAL_ADDRESS UpdateLightCBV(LightManager* lightManager);

	DirectXContext* dxContext_ = nullptr;

	// OutlineMaskパスでモデルを描画するときのシェーダー
	ShaderHandle outlineMaskShader_;			// DrawModel用
	ShaderHandle outlineMaskInstanceShader_;	// DrawModelInstance用

	// アウトライン用マスクを消すシェーダー
	ShaderHandle spriteMaskEraseShader_;
	ShaderHandle particleMaskEraseShader_;		// DrawParticles用
	ShaderHandle gpuParticleMaskEraseShader_;	// DrawGPUParticle用
	ShaderHandle primitiveMaskEraseShader_;		// DrawPrimitive用
	ShaderHandle modelMaskEraseShader_;			// DrawModel(加算などのエフェクト)用

	// アウトラインの上に描くもの(UI・パーティクルなど)の範囲を、アウトライン用マスクに「覆われている」と記録するか
	// (アウトラインのマスクを作った後か、このフレームでアウトラインをかける予定のとき)
	bool ShouldMarkOutlineCover() const;

	// 覆われている印を付けるときのブレンド(ブレンドなしで描いたものは上書き、それ以外は不透明度でブレンド)
	static BlendMode CoverBlendMode(BlendMode blendMode) { return blendMode == BlendMode::None ? BlendMode::None : BlendMode::Normal; }

	// 文字列描画
	std::unique_ptr<TextRenderer> textRenderer_;
	ShaderHandle textShader_;
	ShaderHandle textMaskEraseShader_;

	// ConstantBuffer管理
	ConstantBufferManager* cbManager_ = nullptr;

	// カメラ位置(GPU転送)
	CameraForGPU* cameraData_;
	Microsoft::WRL::ComPtr<ID3D12Resource> cameraBuffer_;

	LightsForGPU* dummyLight_;
	Microsoft::WRL::ComPtr<ID3D12Resource> dummyLightBuffer_;

	// レンダーテクスチャ描画用のカメラ位置・ライト(霧なし)
	CameraForGPU* previewCameraData_ = nullptr;
	Microsoft::WRL::ComPtr<ID3D12Resource> previewCameraBuffer_;
	LightsForGPU* previewLight_ = nullptr;
	Microsoft::WRL::ComPtr<ID3D12Resource> previewLightBuffer_;
	// レンダーテクスチャ描画前のカメラ(描画後に戻す)
	Camera* cameraBeforeRenderTexture_ = nullptr;

	struct ShapeData {
		Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource = nullptr;
		D3D12_VERTEX_BUFFER_VIEW vbv;

		Microsoft::WRL::ComPtr<ID3D12Resource> indexResource = nullptr;
		D3D12_INDEX_BUFFER_VIEW ibv;
	};
	ShapeData plane_;
	ShapeData ring_;
	ShapeData cylinder_;
	ShapeData line_;
	ShapeData sphere_;
	ShapeData circle_;

	// Skybox用データ
	struct SkyboxData {
		ShapeData shapeData;

		Microsoft::WRL::ComPtr<ID3D12Resource> materialResource;
		Microsoft::WRL::ComPtr<ID3D12Resource> transformResource;

		MaterialData* materialData = nullptr;
		TransformationMatrix* transformData = nullptr;
	};
	SkyboxData skybox;

	Camera* camera_;
	Microsoft::WRL::ComPtr<ID3D12Resource> perViewResource_;
	PerView* perViewData_ = nullptr;

	Microsoft::WRL::ComPtr<ID3D12Resource> perFrameResource_;
	PerFrame* perFrameData_ = nullptr;

	std::unique_ptr<SkinningSystem> skinningSystem_;
	std::unique_ptr<ParticleCompute> particleCompute_;

};