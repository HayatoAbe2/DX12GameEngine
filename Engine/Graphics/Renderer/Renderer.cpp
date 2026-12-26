#include <Windows.h>
#include "Renderer.h"
#include "Engine/App/WindowConfig.h"
#include "Engine/Graphics/Core/CommandListManager/CommandListManager.h"
#include "Engine/Graphics/Pipeline/PipelineStateManager/PipelineStateManager.h"
#include "Engine/Graphics/Pipeline/RootSignatureManager/RootSignatureManager.h"
#include "Engine/Graphics/Core/DeviceManager/DeviceManager.h"
#include "Engine/Graphics/Core/DirectXContext/DirectXContext.h"
#include "Engine/Graphics/GPUResource/BufferManager/BufferManager.h"
#include "Engine/SceneObject/Model/Model.h"
#include "Engine/SceneObject/Model/InstancedModel.h"
#include "Engine/SceneObject/Sprite/Sprite.h"
#include "Engine/SceneObject/Particle/ParticleSystem/ParticleSystem.h"
#include "Engine/Scene/Camera/Camera.h"
#include <numbers>
#include <cassert>

void Renderer::Initialize(DirectXContext* dxContext) {
	dxContext_ = dxContext;

	// デバイス
	auto device = dxContext_->GetDeviceManager()->GetDevice();

	// CB管理クラス
	cbManager_ = dxContext->GetConstantBufferManager();

	// カメラバッファ作成
	cameraBuffer_ = dxContext_->GetBufferManager()->CreateUploadBuffer(sizeof(CameraForGPU));
	cameraBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&cameraData_));

	// ライト非使用時のダミー
	dummyLightBuffer_ = dxContext_->GetBufferManager()->CreateUploadBuffer(sizeof(LightsForGPU));
	dummyLightBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&dummyLight_));
	*dummyLight_ = LightsForGPU{}; // 霧などは無効の状態にしておく

	// レンダーテクスチャ描画用のカメラ位置・ライト
	previewCameraBuffer_ = dxContext_->GetBufferManager()->CreateUploadBuffer(sizeof(CameraForGPU));
	previewCameraBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&previewCameraData_));
	previewLightBuffer_ = dxContext_->GetBufferManager()->CreateUploadBuffer(sizeof(LightsForGPU));
	previewLightBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&previewLight_));
	*previewLight_ = LightsForGPU{}; // 霧は無効
	// 平行光源だけにする
	for (auto& light : previewLight_->pointLights) { light.intensity = 0.0f; }
	for (auto& light : previewLight_->spotLights) { light.intensity = 0.0f; }

	skinningSystem_ = std::make_unique<SkinningSystem>();
	particleCompute_ = std::make_unique<ParticleCompute>();

	// OutlineMaskパス用のシェーダー登録
	auto shaderLibrary = dxContext_->GetShaderLibrary();
	outlineMaskShader_ = shaderLibrary->Register("OutlineMask", {
		.vs = L"Resources/Shaders/Object3d.VS.hlsl",
		.ps = L"Resources/Shaders/OutlineMask.PS.hlsl",
		.base = MainPSOType::Standard });
	outlineMaskInstanceShader_ = shaderLibrary->Register("OutlineMaskInstance", {
		.vs = L"Resources/Shaders/Instance.VS.hlsl",
		.ps = L"Resources/Shaders/OutlineMask.PS.hlsl",
		.base = MainPSOType::Instancing });
	// スプライトの下のマスクを消すシェーダー(スプライトと同じ設定で、アルファブレンドで消す)
	spriteMaskEraseShader_ = shaderLibrary->Register("SpriteMaskErase", {
		.vs = L"Resources/Shaders/Object3d.VS.hlsl",
		.ps = L"Resources/Shaders/SpriteMaskErase.PS.hlsl",
		.base = MainPSOType::Sprite });
	// パーティクル・図形・エフェクト用モデルの下のマスクを消すシェーダー(それぞれと同じ設定で、ピクセルシェーダーだけ差し替え)
	particleMaskEraseShader_ = shaderLibrary->Register("ParticleMaskErase", {
		.vs = L"Resources/Shaders/Particle.VS.hlsl",
		.ps = L"Resources/Shaders/ParticleMaskErase.PS.hlsl",
		.base = MainPSOType::Particle });
	gpuParticleMaskEraseShader_ = shaderLibrary->Register("GPUParticleMaskErase", {
		.vs = L"Resources/Shaders/Particle/Particle.VS.hlsl",
		.ps = L"Resources/Shaders/ParticleMaskErase.PS.hlsl",
		.base = MainPSOType::GPUParticle });
	primitiveMaskEraseShader_ = shaderLibrary->Register("PrimitiveMaskErase", {
		.vs = L"Resources/Shaders/Object3d.VS.hlsl",
		.ps = L"Resources/Shaders/SpriteMaskErase.PS.hlsl",
		.base = MainPSOType::Primitive });
	modelMaskEraseShader_ = shaderLibrary->Register("ModelMaskErase", {
		.vs = L"Resources/Shaders/Object3d.VS.hlsl",
		.ps = L"Resources/Shaders/SpriteMaskErase.PS.hlsl",
		.base = MainPSOType::Standard });

	// 文字列描画(スプライトと同じPSO設定で、ピクセルシェーダーだけ文字用)
	textShader_ = shaderLibrary->Register("Text", {
		.vs = L"Resources/Shaders/Object3d.VS.hlsl",
		.ps = L"Resources/Shaders/Text.PS.hlsl",
		.base = MainPSOType::Sprite });
	textMaskEraseShader_ = shaderLibrary->Register("TextMaskErase", {
		.vs = L"Resources/Shaders/Object3d.VS.hlsl",
		.ps = L"Resources/Shaders/TextMaskErase.PS.hlsl",
		.base = MainPSOType::Sprite });
	// 使うフォント(.ttf/.otf/.ttc)。差し替える場合はここのパスを変える
	textRenderer_ = std::make_unique<TextRenderer>();
	textRenderer_->Initialize(dxContext_, "Resources/Debug/Font/msgothic.ttc");

	InitializePlane();
	InitializeRing();
	InitializeCylinder();
	InitializeSkybox();

	// PerView
	perViewResource_ = dxContext_->GetBufferManager()->CreateUploadBuffer(sizeof(PerView));
	perViewResource_->Map(0, nullptr, reinterpret_cast<void**>(&perViewData_));

	// PerFrame
	perFrameResource_ = dxContext_->GetBufferManager()->CreateUploadBuffer(sizeof(PerFrame));
	perFrameResource_->Map(0, nullptr, reinterpret_cast<void**>(&perFrameData_));
}

Matrix4x4 Renderer::UIProjection() {
	// UIは仮想画面(WindowConfig::kSize)の座標。実際のウィンドウ全体に映る範囲を正射影する
	// (縦横比を保って拡大・縮小し、縦横比が違うときは中央に寄せる)
	RECT rect = dxContext_->GetWindowRect();
	const WindowConfig::UIRect visible = WindowConfig::VisibleUIRect({ float(rect.right), float(rect.bottom) });
	return MakeOrthographicMatrix(
		visible.origin.x, visible.origin.y,
		visible.origin.x + visible.size.x, visible.origin.y + visible.size.y,
		0.0f, 100.0f);
}

void Renderer::UpdateSpriteTransform(Sprite* sprite) {
	Transform transform{};
	Vector2 size = sprite->GetSize();
	Vector2 pos = sprite->GetPosition();
	float rot = sprite->GetRotation();
	transform.scale = { size.x, size.y, 1.0f };
	transform.translate = { pos.x,pos.y, 0.0f };
	transform.rotate = { 0.0f,0.0f,rot };
	// トランスフォーム
	TransformationMatrix data;
	data.World = MakeAffineMatrix(transform);
	data.WVP = Multiply(data.World, UIProjection());
	data.WorldInverseTranspose = Transpose(Inverse(data.World));

	auto cbAddress = dxContext_->GetConstantBufferManager()->UploadTransform(data); // gpu送信
	// トランスフォームCBV
	dxContext_->GetCommandListManager()->GetCommandList()->SetGraphicsRootConstantBufferView(1, cbAddress);
}

void Renderer::DrawModel(Model* model, LightManager* lightManager, BlendMode blendMode, ShaderHandle shader) {
	// GPUに渡すデータの更新
	const D3D12_GPU_VIRTUAL_ADDRESS cameraCBV = UpdateCameraCBV();
	const D3D12_GPU_VIRTUAL_ADDRESS lightCBV = UpdateLightCBV(lightManager);

	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();
	auto pso = dxContext_->GetPipelineStateManager()->GetPSO(MainPSOType::Standard, blendMode);
	auto rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::Standard).Get();
	// エフェクト(加算など)のモデルは、下にアウトラインが出ないようにマスクに印を付ける
	const bool markCover = IsScenePass() && blendMode != BlendMode::None && blendMode != BlendMode::Normal && ShouldMarkOutlineCover();
	if (IsOutlineMaskPass()) {
		// OutlineMaskパスでは、マスク用のシェーダーで描画
		// 加算にして r(アウトラインをかける)だけを足し、先に描いたパーティクルなどの印(g)は残す
		shader = outlineMaskShader_;
		blendMode = BlendMode::Add;
	}
	if (shader.IsValid()) {
		// 指定されたシェーダーに差し替え
		auto shaderLibrary = dxContext_->GetShaderLibrary();
		assert(shaderLibrary->GetBase(shader) == MainPSOType::Standard);
		pso = shaderLibrary->GetPSO(shader, blendMode);
		rootSig = shaderLibrary->GetRootSignature(shader);
	}
	if (!model->GetData()->JointWeights.empty()) {
		// GPUでのスキニング処理
		auto computePSO = dxContext_->GetPipelineStateManager()->GetSkinningComputePSO();
		auto computeRootSignature = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::SkinningCompute).Get();
		skinningSystem_->TransitionOutputBufferToUAV(cmdList.Get(), model);
		skinningSystem_->Dispatch(cmdList.Get(), model, computePSO, computeRootSignature, dxContext_->GetSRVManager());
		skinningSystem_->TransitionOutputBufferToVB(cmdList.Get(), model);
	}

	// PSO設定
	cmdList->SetPipelineState(pso);
	// RootSignatureを設定
	cmdList->SetGraphicsRootSignature(rootSig);
	// トポロジを三角形に設定
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	// カメラ
	cmdList->SetGraphicsRootConstantBufferView(4, cameraCBV);
	// ライト
	cmdList->SetGraphicsRootConstantBufferView(5, lightCBV);

	DrawNode(model, cmdList, model->GetRootNode(), MakeIdentity4x4());

	if (markCover) {
		// ルートシグネチャはそのまま。マスクへの描画先とPSOだけ差し替えて同じモデルを描画
		dxContext_->BeginPass(RenderPass::OutlineMask);
		cmdList->SetPipelineState(dxContext_->GetShaderLibrary()->GetPSO(modelMaskEraseShader_, CoverBlendMode(blendMode)));
		DrawNode(model, cmdList, model->GetRootNode(), MakeIdentity4x4());
		dxContext_->BeginPass(RenderPass::Scene);
	}
}

bool Renderer::ShouldMarkOutlineCover() const {
	// レンダーテクスチャにはアウトラインをかけないので、印も付けない
	if (dxContext_->IsRenderingToTexture()) { return false; }
	return dxContext_->IsOutlineMaskUsed() || dxContext_->HasPostEffect(PostEffectType::Outline);
}

D3D12_GPU_VIRTUAL_ADDRESS Renderer::UpdateCameraCBV() {
	if (IsRenderingToTexture()) {
		// メイン画面のカメラ位置は書き換えない
		previewCameraData_->position = camera_->transform_.translate;
		return previewCameraBuffer_->GetGPUVirtualAddress();
	}
	cameraData_->position = camera_->transform_.translate;
	return cameraBuffer_->GetGPUVirtualAddress();
}

D3D12_GPU_VIRTUAL_ADDRESS Renderer::UpdateLightCBV(LightManager* lightManager) {
	if (IsRenderingToTexture()) {
		// 霧なし・平行光源だけのライト
		return previewLightBuffer_->GetGPUVirtualAddress();
	}
	if (lightManager) {
		lightManager->Update();
		return lightManager->GetLightResource()->GetGPUVirtualAddress();
	}
	return dummyLightBuffer_->GetGPUVirtualAddress();
}

std::unique_ptr<RenderTexture> Renderer::CreateRenderTexture(uint32_t width, uint32_t height, const Vector4& clearColor) {
	auto renderTexture = std::make_unique<RenderTexture>();
	renderTexture->Initialize(dxContext_, width, height, clearColor);
	return renderTexture;
}

void Renderer::BeginRenderTexture(RenderTexture* renderTexture, Camera* camera, bool clear) {
	assert(camera);
	dxContext_->BeginRenderTexture(renderTexture, clear);
	// カメラを差し替え(DirectXContext側のカメラはポストエフェクト用なので、メイン画面のままにする)
	cameraBeforeRenderTexture_ = camera_;
	camera_ = camera;
}

void Renderer::EndRenderTexture() {
	dxContext_->EndRenderTexture();
	camera_ = cameraBeforeRenderTexture_;
	cameraBeforeRenderTexture_ = nullptr;
}

void Renderer::DrawModelInstance(InstancedModel* model, LightManager* lightManager, BlendMode blendMode, ShaderHandle shader) {
	// 後から追加してバッファに入らなくなっていたら、大きくして作り直す
	EnsureInstanceCapacity(model);
	if (model->GetNumInstance() == 0) { return; } // 全部消したとき

	// GPUに渡すデータの更新
	const D3D12_GPU_VIRTUAL_ADDRESS cameraCBV = UpdateCameraCBV();
	const D3D12_GPU_VIRTUAL_ADDRESS lightCBV = UpdateLightCBV(lightManager);

	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();
	auto pso = dxContext_->GetPipelineStateManager()->GetPSO(MainPSOType::Instancing, blendMode);
	auto rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::Instancing).Get();
	if (IsOutlineMaskPass()) {
		// OutlineMaskパスでは、マスク用のシェーダーで描画(DrawModelと同じく加算で、先に付けた印を残す)
		shader = outlineMaskInstanceShader_;
		blendMode = BlendMode::Add;
	}
	if (shader.IsValid()) {
		// 指定されたシェーダーに差し替え
		auto shaderLibrary = dxContext_->GetShaderLibrary();
		assert(shaderLibrary->GetBase(shader) == MainPSOType::Instancing);
		pso = shaderLibrary->GetPSO(shader, blendMode);
		rootSig = shaderLibrary->GetRootSignature(shader);
	}

	// PSO設定
	cmdList->SetPipelineState(pso);
	// RootSignatureを設定
	cmdList->SetGraphicsRootSignature(rootSig);
	// トポロジを三角形に設定
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	// wvp用のCBufferの場所を設定
	cmdList->SetGraphicsRootConstantBufferView(1, model->GetInstanceCBV());
	// インスタンス用SRVの設定
	cmdList->SetGraphicsRootDescriptorTable(4, model->GetParticleSRVHandle());
	// カメラ
	cmdList->SetGraphicsRootConstantBufferView(5, cameraCBV);
	// ライト
	cmdList->SetGraphicsRootConstantBufferView(6, lightCBV);

	DrawNodeInstance(model, cmdList, model->GetRootNode(), MakeIdentity4x4());
}

void Renderer::DrawParticles(ParticleSystem* particleSys, BlendMode blendMode) {
	// Scene以外のパスではモデル以外は描画しない
	if (!IsScenePass()) { return; }

	particleSys->PreDraw(camera_);
	const UINT drawCount = UINT(particleSys->GetDrawCount());
	if (drawCount == 0) { return; } // 1つも出ていないとき

	Material* material = particleSys->GetMaterial();
	// マテリアル更新
	material->UpdateGPU();

	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();
	auto pso = dxContext_->GetPipelineStateManager()->GetPSO(MainPSOType::Particle, blendMode);
	auto rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::Particle).Get();

	cmdList->SetPipelineState(pso);
	cmdList->SetGraphicsRootSignature(rootSig);
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	UINT indexCountPerInstance = 6;
	// planeのVB・IB
	cmdList->IASetVertexBuffers(0, 1, &plane_.vbv);
	cmdList->IASetIndexBuffer(&plane_.ibv);

	// マテリアルCBufferの場所を設定
	cmdList->SetGraphicsRootConstantBufferView(0, material->GetCBV()->GetGPUVirtualAddress());
	// wvp用のCBufferの場所を設定
	cmdList->SetGraphicsRootConstantBufferView(1, particleSys->GetInstanceCBV());
	// SRVの設定
	cmdList->SetGraphicsRootDescriptorTable(2, material->GetTextureSRVHandle());
	// インスタンス用SRVの設定
	cmdList->SetGraphicsRootDescriptorTable(3, particleSys->GetParticleSRVHandle());
	// ドローコール
	cmdList->DrawIndexedInstanced(indexCountPerInstance, drawCount, 0, 0, 0);

	// パーティクルの上にアウトラインが出ないよう、マスクに覆われている印を付ける
	if (ShouldMarkOutlineCover()) {
		// ルートシグネチャ、CBV、頂点バッファ、SRVはそのまま。マスクへの描画先とPSOだけ差し替えて同じパーティクルを描画
		dxContext_->BeginPass(RenderPass::OutlineMask);
		cmdList->SetPipelineState(dxContext_->GetShaderLibrary()->GetPSO(particleMaskEraseShader_, CoverBlendMode(blendMode)));
		cmdList->DrawIndexedInstanced(indexCountPerInstance, drawCount, 0, 0, 0);
		dxContext_->BeginPass(RenderPass::Scene);
	}
}

void Renderer::DrawGPUParticle(ParticleSystem* particleSys, BlendMode blendMode) {
	// Scene以外のパスではモデル以外は描画しない
	if (!IsScenePass()) { return; }
	// ビュー行列のバッファがメイン画面用の1つだけなので、レンダーテクスチャには描かない
	if (IsRenderingToTexture()) { return; }

	Material* material = particleSys->GetMaterial();
	// マテリアル更新
	material->UpdateGPU();

	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();
	{
		auto pso = dxContext_->GetPipelineStateManager()->GetParticleEmitPSO();
		auto rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::ParticleEmit).Get();
		particleCompute_->Emit(cmdList.Get(), particleSys, pso, rootSig, dxContext_->GetSRVManager(), perFrameResource_);

		pso = dxContext_->GetPipelineStateManager()->GetParticleUpdatePSO();
		rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::ParticleUpdate).Get();
		particleCompute_->Update(cmdList.Get(), particleSys, pso, rootSig, dxContext_->GetSRVManager(), perFrameResource_);
	}

	auto pso = dxContext_->GetPipelineStateManager()->GetPSO(MainPSOType::GPUParticle, blendMode);
	auto rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::GPUParticle).Get();
	cmdList->SetPipelineState(pso);
	cmdList->SetGraphicsRootSignature(rootSig);
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	UINT indexCountPerInstance = 6;
	// planeのVB・IB
	cmdList->IASetVertexBuffers(0, 1, &plane_.vbv);
	cmdList->IASetIndexBuffer(&plane_.ibv);

	cmdList->SetGraphicsRootConstantBufferView(0, perViewResource_->GetGPUVirtualAddress());
	cmdList->SetGraphicsRootDescriptorTable(1, particleSys->GetParticleSRVHandle());
	cmdList->SetGraphicsRootConstantBufferView(2, material->GetCBV()->GetGPUVirtualAddress());
	cmdList->SetGraphicsRootDescriptorTable(3, material->GetTextureSRVHandle());
	cmdList->DrawIndexedInstanced(indexCountPerInstance, particleSys->GetNumInstance(), 0, 0, 0);

	// パーティクルの上にアウトラインが出ないよう、マスクに覆われている印を付ける
	if (ShouldMarkOutlineCover()) {
		dxContext_->BeginPass(RenderPass::OutlineMask);
		cmdList->SetPipelineState(dxContext_->GetShaderLibrary()->GetPSO(gpuParticleMaskEraseShader_, CoverBlendMode(blendMode)));
		cmdList->DrawIndexedInstanced(indexCountPerInstance, particleSys->GetNumInstance(), 0, 0, 0);
		dxContext_->BeginPass(RenderPass::Scene);
	}
}

void Renderer::DrawPrimitive(Primitive* primitive, BlendMode blendMode) {
	// Scene以外のパスではモデル以外は描画しない
	if (!IsScenePass()) { return; }

	Material* material = primitive->GetMaterial();
	// マテリアル更新
	material->UpdateGPU();

	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();
	auto pso = dxContext_->GetPipelineStateManager()->GetPSO(MainPSOType::Primitive, blendMode);
	auto rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::Standard).Get();
	cmdList->SetPipelineState(pso);
	cmdList->SetGraphicsRootSignature(rootSig);
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	// トランスフォーム
	TransformationMatrix data;
	data.World = MakeAffineMatrix(primitive->transform_);
	data.WVP = data.World
		* camera_->viewMatrix_
		* camera_->projectionMatrix_;
	data.WorldInverseTranspose = Transpose(Inverse(data.World));

	auto cbAddress = dxContext_->GetConstantBufferManager()->UploadTransform(data); // gpu送信
	// トランスフォームCBV
	cmdList->SetGraphicsRootConstantBufferView(1, cbAddress);
	cmdList->SetGraphicsRootConstantBufferView(0, material->GetCBV()->GetGPUVirtualAddress());

	UINT indexCount = 6;
	switch (primitive->shape_) {
	case PrimitiveShape::Plane:
		cmdList->IASetVertexBuffers(0, 1, &plane_.vbv);
		cmdList->IASetIndexBuffer(&plane_.ibv);
		indexCount = 6;
		break;
	case PrimitiveShape::Ring:
		cmdList->IASetVertexBuffers(0, 1, &ring_.vbv);
		cmdList->IASetIndexBuffer(&ring_.ibv);
		indexCount = 6 * 32;
		break;
	case PrimitiveShape::Cylinder:
		cmdList->IASetVertexBuffers(0, 1, &cylinder_.vbv);
		cmdList->IASetIndexBuffer(&cylinder_.ibv);
		indexCount = 6 * 32;
		break;
	}

	// SRVの設定
	cmdList->SetGraphicsRootDescriptorTable(2, material->GetTextureSRVHandle());

	// ドローコール
	cmdList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);

	// 図形(エフェクトのリングなど)の上にアウトラインが出ないよう、マスクに覆われている印を付ける
	if (ShouldMarkOutlineCover()) {
		dxContext_->BeginPass(RenderPass::OutlineMask);
		cmdList->SetPipelineState(dxContext_->GetShaderLibrary()->GetPSO(primitiveMaskEraseShader_, CoverBlendMode(blendMode)));
		cmdList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);
		dxContext_->BeginPass(RenderPass::Scene);
	}
};

void Renderer::DrawSprite(Sprite* sprite, BlendMode blendMode) {
	// Scene以外のパスではモデル以外は描画しない
	if (!IsScenePass()) { return; }

	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();
	auto pso = dxContext_->GetPipelineStateManager()->GetPSO(MainPSOType::Sprite, blendMode);
	auto rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::Standard).Get();

	sprite->UpdateMaterial();
	// PSO設定
	cmdList->SetPipelineState(pso);
	// RootSignatureを設定
	cmdList->SetGraphicsRootSignature(rootSig);
	// トポロジを三角形に設定
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	UpdateSpriteTransform(sprite);
	// マテリアルCBufferの場所を設定
	cmdList->SetGraphicsRootConstantBufferView(0, sprite->GetMaterialCBV());
	// Spriteの描画。変更が必要なものだけ変更する
	cmdList->IASetIndexBuffer(&sprite->GetIBV());	// IBVを設定
	cmdList->IASetVertexBuffers(0, 1, &sprite->GetVBV());	// VBVを設定
	// SRVの設定
	cmdList->SetGraphicsRootDescriptorTable(2, sprite->GetTextureSRVHandle());
	// ドローコール
	cmdList->DrawIndexedInstanced(6, 1, 0, 0, 0);

	// スプライトの下のマスクを消して(覆われている印を付けて)アウトラインが出ないようにする
	// OutlineMaskパスより前に描くもの(ワールド上のアイテムのアイコン・説明など)も、マスクパスで印が残るので対象にする
	if (ShouldMarkOutlineCover()) {
		// ルートシグネチャ、CBV、頂点バッファ、SRVはそのまま。マスクへの描画先とPSOだけ差し替えて同じスプライトを描画
		dxContext_->BeginPass(RenderPass::OutlineMask);
		cmdList->SetPipelineState(dxContext_->GetShaderLibrary()->GetPSO(spriteMaskEraseShader_, CoverBlendMode(blendMode)));
		cmdList->DrawIndexedInstanced(6, 1, 0, 0, 0);
		dxContext_->BeginPass(RenderPass::Scene);
	}
}

void Renderer::DrawString(const std::string& utf8, const Vector2& pos, const TextStyle& style) {
	// Scene以外のパスではモデル以外は描画しない
	if (!IsScenePass()) { return; }

	// 頂点データとアトラスの更新(コピーコマンドは、このDrawより前に積まれる)
	TextBatch batch;
	if (!textRenderer_->Build(utf8, pos, style, batch)) { return; }

	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();
	auto shaderLibrary = dxContext_->GetShaderLibrary();

	cmdList->SetPipelineState(shaderLibrary->GetPSO(textShader_, BlendMode::Normal));
	cmdList->SetGraphicsRootSignature(shaderLibrary->GetRootSignature(textShader_));
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	// 頂点はUI座標で作っているので、スプライトと同じ正射影だけ掛ける
	TransformationMatrix data;
	data.World = MakeIdentity4x4();
	data.WVP = UIProjection();
	data.WorldInverseTranspose = MakeIdentity4x4();
	auto cbAddress = dxContext_->GetConstantBufferManager()->UploadTransform(data);

	cmdList->SetGraphicsRootConstantBufferView(0, batch.paramsCBV);
	cmdList->SetGraphicsRootConstantBufferView(1, cbAddress);
	cmdList->IASetVertexBuffers(0, 1, &batch.vbv);
	cmdList->IASetIndexBuffer(&batch.ibv);
	cmdList->SetGraphicsRootDescriptorTable(2, batch.atlasSRV);
	cmdList->DrawIndexedInstanced(batch.indexCount, 1, 0, batch.baseVertex, 0);

	// 文字も、スプライトと同様に下のマスクを消してアウトラインが出ないようにする
	if (ShouldMarkOutlineCover()) {
		dxContext_->BeginPass(RenderPass::OutlineMask);
		cmdList->SetPipelineState(shaderLibrary->GetPSO(textMaskEraseShader_, BlendMode::Normal));
		cmdList->DrawIndexedInstanced(batch.indexCount, 1, 0, batch.baseVertex, 0);
		dxContext_->BeginPass(RenderPass::Scene);
	}
}

void Renderer::DrawNode(Model* model, Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmdList, ModelNode* node, const Matrix4x4& parentWorld) {
	Matrix4x4 modelWorld = MakeAffineMatrix(model->GetTransform());
	Matrix4x4 nodeWorld = node->localMatrix * parentWorld;

	// トランスフォーム更新
	TransformationMatrix data;
	if (model->GetData()->JointWeights.empty()) {
		// 静的モデル
		data.World = nodeWorld * modelWorld;
	} else {
		// スキニングモデル
		data.World = modelWorld;
	}
	data.WVP = data.World
		* camera_->viewMatrix_
		* camera_->projectionMatrix_;
	data.WorldInverseTranspose = Transpose(Inverse(data.World));
	auto cbAddress = dxContext_->GetConstantBufferManager()->UploadTransform(data); // gpu送信
	cmdList->SetGraphicsRootConstantBufferView(1, cbAddress);

	// メッシュを描画
	for (uint32_t meshIndex : node->meshIndices) {
		DrawMesh(model, model->GetData()->meshes[meshIndex], model->GetMesh()[meshIndex]);
	}

	// 子ノード
	for (auto& child : node->children) {
		DrawNode(model, cmdList, child.get(), nodeWorld);
	}
}

void Renderer::DrawMesh(Model* model, const MeshData& meshData, const MeshRuntime& meshRuntime) {
	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();

	auto& data = meshData.subMeshes;
	auto& runtime = meshRuntime.subMeshes;
	for (int i = 0; i < data.size(); ++i) {
		Material* material = model->GetMaterial(data[i].materialIndex_);

		// マテリアル更新
		material->UpdateGPU();

		// マテリアルCBufferの場所を設定
		cmdList->SetGraphicsRootConstantBufferView(0, material->GetCBV()->GetGPUVirtualAddress());

		if (!model->IsUseAnimation()) {
			// VBVを設定
			cmdList->IASetVertexBuffers(0, 1, &data[i].vertexBufferView_);
		} else {
			cmdList->IASetVertexBuffers(0, 1, &runtime[i].outputVBV_);
		}

		// IBV
		cmdList->IASetIndexBuffer(&data[i].ibv_);

		// SRVの設定
		cmdList->SetGraphicsRootDescriptorTable(2, material->GetTextureSRVHandle());
		cmdList->SetGraphicsRootDescriptorTable(3, material->GetEnvironmentTextureSRVHandle());

		// ドローコール
		cmdList->DrawIndexedInstanced(UINT(data[i].indices_.size()), 1, 0, 0, 0);
	}
}

void Renderer::EnsureInstanceCapacity(InstancedModel* model) {
	if (!model->NeedsInstanceBufferGrow()) { return; }

	// 足すたびに作り直さないよう、倍にしていく
	const int capacity = (std::max)(model->GetNumInstance(), model->GetInstanceCapacity() * kInstanceGrowRate);
	Microsoft::WRL::ComPtr<ID3D12Resource> oldResource =
		model->CreateInstanceBuffer(dxContext_->GetBufferManager(), dxContext_->GetSRVManager(), capacity);

	// 前のバッファは、このフレームの描画で使っているかもしれないので、GPUが終わってから消す
	if (oldResource) {
		if (auto releaseList = dxContext_->GetDeferredReleaseList().lock()) {
			releaseList->resources.push_back(std::move(oldResource));
		}
	}
}

void Renderer::DrawNodeInstance(InstancedModel* model, Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmdList, ModelNode* node, const Matrix4x4& parentWorld) {
	Matrix4x4 nodeWorld = parentWorld * node->localMatrix;

	// トランスフォーム更新
	model->UpdateInstanceTransformWithNode(camera_, nodeWorld, model->GetInstanceColor());

	// メッシュを描画
	for (uint32_t meshIndex : node->meshIndices) {
		DrawMeshInstance(model, model->GetData()->meshes[meshIndex]);
	}

	// 子ノード
	for (auto& child : node->children) {
		DrawNodeInstance(model, cmdList, child.get(), nodeWorld);
	}
}

void Renderer::DrawMeshInstance(InstancedModel* model, const MeshData& mesh) {
	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();

	// 各メッシュを描画
	for (const auto& subMesh : mesh.subMeshes) {
		Material* material = model->GetMaterial(subMesh.materialIndex_);

		// マテリアル更新
		material->UpdateGPU();

		// マテリアルCBufferの場所を設定
		cmdList->SetGraphicsRootConstantBufferView(0, material->GetCBV()->GetGPUVirtualAddress());
		// VBV
		cmdList->IASetVertexBuffers(0, 1, &subMesh.vertexBufferView_);	// VBVを設定
		// IBV
		cmdList->IASetIndexBuffer(&subMesh.ibv_);
		// SRVの設定
		cmdList->SetGraphicsRootDescriptorTable(2, material->GetTextureSRVHandle());
		cmdList->SetGraphicsRootDescriptorTable(3, material->GetEnvironmentTextureSRVHandle());
		// ドローコール
		cmdList->DrawIndexedInstanced(UINT(subMesh.indices_.size()), model->GetNumInstance(), 0, 0, 0);
	}
}

void Renderer::InitializePlane() {
	auto bufferManager = dxContext_->GetBufferManager();
	UINT sizeInBytes = sizeof(VertexData) * 4;

	// 頂点リソース
	plane_.vertexResource = bufferManager->CreateUploadBuffer(sizeInBytes);
	// VBV
	plane_.vbv.BufferLocation = plane_.vertexResource->GetGPUVirtualAddress();
	plane_.vbv.SizeInBytes = sizeInBytes;
	plane_.vbv.StrideInBytes = sizeof(VertexData);

	// 頂点を設定
	VertexData* vertices = nullptr;
	plane_.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&vertices));
	// 右(0,1,2),(2,1,3)
	vertices[0] = { {-0.5f, -0.5f, 0.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[1] = { {-0.5f, 0.5f, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[2] = { {0.5f, -0.5f, 0.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[3] = { {0.5f, 0.5f, 0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f, 1.0f, 1.0f} };

	// indexリソース
	plane_.indexResource = bufferManager->CreateUploadBuffer(sizeof(uint32_t) * 6);
	// IBV
	plane_.ibv.BufferLocation = plane_.indexResource->GetGPUVirtualAddress();
	plane_.ibv.SizeInBytes = sizeof(uint32_t) * 6;
	plane_.ibv.Format = DXGI_FORMAT_R32_UINT;
	// データ
	uint32_t* indexData = nullptr;
	plane_.indexResource->Map(0, nullptr, reinterpret_cast<void**>(&indexData));
	indexData[0] = 0;	indexData[1] = 1;	indexData[2] = 2; indexData[3] = 1;	indexData[4] = 3;	indexData[5] = 2;
}

void Renderer::InitializeRing() {
	auto bufferManager = dxContext_->GetBufferManager();

	const uint32_t kRingDivide = 32;
	const float kOuterRadius = 1.0f; // 外側
	const float kInnerRadius = 0.2f; // 内側
	const float radianPerDivide = 2.0f * std::numbers::pi_v<float> / float(kRingDivide);

	UINT sizeInBytes = sizeof(VertexData) * (kRingDivide + 1) * 2;
	// 頂点リソース
	ring_.vertexResource = bufferManager->CreateUploadBuffer(sizeInBytes);
	// VBV
	ring_.vbv.BufferLocation = ring_.vertexResource->GetGPUVirtualAddress();
	ring_.vbv.SizeInBytes = sizeInBytes;
	ring_.vbv.StrideInBytes = sizeof(VertexData);

	VertexData* vertices = nullptr;
	ring_.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&vertices));

	for (uint32_t index = 0; index < kRingDivide + 1; ++index) {
		float angle = index * radianPerDivide;
		float s = std::sin(angle);
		float c = std::cos(angle);
		float u = float(index) / float(kRingDivide);

		vertices[index * 2 + 0] = { { -s * kOuterRadius, c * kOuterRadius, 0, 1}, {u, 0}, {0,0,-1},{1,1,1,1} };
		vertices[index * 2 + 1] = { { -s * kInnerRadius, c * kInnerRadius, 0, 1}, {u, 1}, {0,0,-1},{1,1,1,1} };
	}
	// i周したところをきれいに補間する
	vertices[kRingDivide * 2 + 0].texcoord.x = 1.0f;
	vertices[kRingDivide * 2 + 1].texcoord.x = 1.0f;

	// indexリソース
	ring_.indexResource = bufferManager->CreateUploadBuffer(sizeof(uint32_t) * 6 * kRingDivide);
	// IBV
	ring_.ibv.BufferLocation = ring_.indexResource->GetGPUVirtualAddress();
	ring_.ibv.SizeInBytes = sizeof(uint32_t) * 6 * kRingDivide;
	ring_.ibv.Format = DXGI_FORMAT_R32_UINT;
	// データ
	uint32_t* indexData = nullptr;
	ring_.indexResource->Map(0, nullptr, reinterpret_cast<void**>(&indexData));
	for (uint32_t index = 0; index < kRingDivide; ++index) {
		uint32_t currentOuter = index * 2;
		uint32_t currentInner = index * 2 + 1;
		uint32_t nextOuter = (index + 1) * 2;
		uint32_t nextInner = (index + 1) * 2 + 1;
		uint32_t idx = index * 6;

		indexData[idx + 0] = currentOuter;
		indexData[idx + 1] = nextOuter;
		indexData[idx + 2] = currentInner;

		indexData[idx + 3] = nextOuter;
		indexData[idx + 4] = nextInner;
		indexData[idx + 5] = currentInner;
	}
}

void Renderer::InitializeCylinder() {
	auto bufferManager = dxContext_->GetBufferManager();

	const uint32_t kCylinderDivide = 32;
	const float kTopRadius = 1.0f;
	const float kBottomRadius = 1.0f;
	const float kHeight = 3.0f;
	const float radianPerDivide = 2.0f * std::numbers::pi_v<float> / float(kCylinderDivide);

	UINT sizeInBytes = sizeof(VertexData) * (kCylinderDivide + 1) * 2;
	// 頂点リソース
	cylinder_.vertexResource = bufferManager->CreateUploadBuffer(sizeInBytes);
	// VBV
	cylinder_.vbv.BufferLocation = cylinder_.vertexResource->GetGPUVirtualAddress();
	cylinder_.vbv.SizeInBytes = sizeInBytes;
	cylinder_.vbv.StrideInBytes = sizeof(VertexData);

	VertexData* vertices = nullptr;
	cylinder_.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&vertices));

	for (uint32_t index = 0; index < kCylinderDivide + 1; ++index) {
		float sin = std::sin(index * radianPerDivide);
		float cos = std::cos(index * radianPerDivide);
		float u = float(index) / float(kCylinderDivide);

		vertices[index * 2 + 0] = { { -sin * kTopRadius, kHeight, cos * kTopRadius, 1}, {u, 0}, {-sin, 0, cos},{1,1,1,1} };
		vertices[index * 2 + 1] = { { -sin * kBottomRadius, 0, cos * kBottomRadius, 1}, {u, 1}, {-sin,0,cos},{1,1,1,1} };
	}
	vertices[kCylinderDivide * 2 + 0].texcoord.x = 1;
	vertices[kCylinderDivide * 2 + 1].texcoord.x = 1;

	// indexリソース
	cylinder_.indexResource = bufferManager->CreateUploadBuffer(sizeof(uint32_t) * 6 * kCylinderDivide);
	// IBV
	cylinder_.ibv.BufferLocation = cylinder_.indexResource->GetGPUVirtualAddress();
	cylinder_.ibv.SizeInBytes = sizeof(uint32_t) * 6 * kCylinderDivide;
	cylinder_.ibv.Format = DXGI_FORMAT_R32_UINT;
	// データ
	uint32_t* indexData = nullptr;
	cylinder_.indexResource->Map(0, nullptr, reinterpret_cast<void**>(&indexData));
	for (uint32_t index = 0; index < kCylinderDivide; ++index) {
		uint32_t currentTop = index * 2;
		uint32_t currentBottom = index * 2 + 1;
		uint32_t nextTop = (index + 1) * 2;
		uint32_t nextBottom = (index + 1) * 2 + 1;

		uint32_t i = index * 6;
		indexData[i + 0] = currentTop;
		indexData[i + 1] = nextTop;
		indexData[i + 2] = currentBottom;
		indexData[i + 3] = nextTop;
		indexData[i + 4] = nextBottom;
		indexData[i + 5] = currentBottom;
	}
}

void Renderer::InitializeLine() {
	auto bufferManager = dxContext_->GetBufferManager();
	int maxLines = 4096;

	UINT sizeInBytes = sizeof(VertexData) * maxLines * 2;
	// 頂点リソース
	line_.vertexResource = bufferManager->CreateUploadBuffer(sizeInBytes);
	// VBV
	line_.vbv.BufferLocation = line_.vertexResource->GetGPUVirtualAddress();
	line_.vbv.SizeInBytes = sizeInBytes;
	line_.vbv.StrideInBytes = sizeof(VertexData);

	VertexData* vertices = nullptr;
	line_.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&vertices));

}

void Renderer::InitializeSphere() {
	auto bufferManager = dxContext_->GetBufferManager();

	// 分割数
	const uint32_t kSubdivision = 16;
	const float kLonEvery = 2.0f * std::numbers::pi_v<float> / float(kSubdivision);
	const float kLatEvery = std::numbers::pi_v<float> / float(kSubdivision);

	UINT sizeInBytes = sizeof(VertexData) * kSubdivision * kSubdivision * 6;
	// 頂点リソース
	sphere_.vertexResource = bufferManager->CreateUploadBuffer(sizeInBytes);
	// VBV
	sphere_.vbv.BufferLocation = sphere_.vertexResource->GetGPUVirtualAddress();
	sphere_.vbv.SizeInBytes = sizeInBytes;
	sphere_.vbv.StrideInBytes = sizeof(VertexData);

	VertexData* vertices = nullptr;
	sphere_.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&vertices));

	// 頂点データの書き込み
	for (uint32_t latIndex = 0; latIndex < kSubdivision; ++latIndex) {
		// 各バンドの南端緯度と北端緯度
		float lat = -0.5f * std::numbers::pi_v<float> + kLatEvery * float(latIndex);
		float latN = lat + kLatEvery;
		// sin/cos を一度だけ計算
		float cosLat = cos(lat);
		float sinLat = sin(lat);
		float cosLatN = cos(latN);
		float sinLatN = sin(latN);

		for (uint32_t lonIndex = 0; lonIndex < kSubdivision; ++lonIndex) {
			float lon = kLonEvery * float(lonIndex);
			float cosLon = cos(lon);
			float sinLon = sin(lon);
			float cosNextLon = cos(lon + kLonEvery);
			float sinNextLon = sin(lon + kLonEvery);

			// テクスチャ座標
			float u = float(lonIndex) / float(kSubdivision);
			float nextU = float(lonIndex + 1) / float(kSubdivision);
			float v = 1.0f - float(latIndex) / float(kSubdivision);
			float nextV = 1.0f - float(latIndex + 1) / float(kSubdivision);

			uint32_t start = (latIndex * kSubdivision + lonIndex) * 6;

			// 頂点位置
			// BL
			vertices[start].position = { cosLat * cosLon,  sinLat,  cosLat * sinLon, 1.0f };
			vertices[start].texcoord = { u,  v };
			// BR
			vertices[start + 1].position = { cosLat * cosNextLon, sinLat,  cosLat * sinNextLon, 1.0f };
			vertices[start + 1].texcoord = { nextU, v };
			// TL
			vertices[start + 2].position = { cosLatN * cosLon,  sinLatN, cosLatN * sinLon, 1.0f };
			vertices[start + 2].texcoord = { u,  nextV };
			// TR 
			vertices[start + 3].position = { cosLatN * cosNextLon, sinLatN, cosLatN * sinNextLon, 1.0f };
			vertices[start + 3].texcoord = { nextU, nextV };

			// 同じ座標の頂点を代入
			vertices[start + 4] = vertices[start + 2]; // TL
			vertices[start + 5] = vertices[start + 1]; // BR

			// 法線
			for (UINT i = 0; i < 6; ++i) {
				vertices[start + i].normal = Normalize(Vector3{ vertices[start + i].position.x, vertices[start + i].position.y,vertices[start + i].position.z });
			}
		}
	}

	// indexリソース
	sphere_.indexResource = bufferManager->CreateUploadBuffer(sizeof(uint32_t) * kSubdivision * kSubdivision * 6);
	// IBV
	sphere_.ibv.BufferLocation = sphere_.indexResource->GetGPUVirtualAddress();
	sphere_.ibv.SizeInBytes = sizeof(uint32_t) * kSubdivision * kSubdivision * 6;
	sphere_.ibv.Format = DXGI_FORMAT_R32_UINT;
	// データ
	uint32_t* indexData = nullptr;
	sphere_.indexResource->Map(0, nullptr, reinterpret_cast<void**>(&indexData));
	for (uint32_t latIndex = 0; latIndex < kSubdivision; ++latIndex) {
		for (uint32_t lonIndex = 0; lonIndex < kSubdivision; ++lonIndex) {

			uint32_t start = (latIndex * kSubdivision + lonIndex) * 6;
			uint32_t i = start;

			// 1枚の四角形（2三角形）
			indexData[i + 0] = start + 0; // BL
			indexData[i + 1] = start + 1; // BR
			indexData[i + 2] = start + 2; // TL

			indexData[i + 3] = start + 1; // BR
			indexData[i + 4] = start + 3; // TR
			indexData[i + 5] = start + 2; // TL
		}
	}
}

void Renderer::InitializeCircle() {
	auto bufferManager = dxContext_->GetBufferManager();

	constexpr uint32_t kCircleDivide = 64;
	constexpr float kRadius = 1.0f;

	const uint32_t vertexCount = kCircleDivide + 1;
	const uint32_t indexCount = kCircleDivide * 3;

	// ========================================
	// Vertex
	// ========================================

	circle_.vertexResource = bufferManager->CreateUploadBuffer(sizeof(VertexData) * vertexCount);
	VertexData* vertexData = nullptr;

	circle_.vertexResource->Map(
		0,
		nullptr,
		reinterpret_cast<void**>(&vertexData)
	);

	// 中心頂点
	vertexData[0] = {
		{ 0.0f, 0.0f, 0.0f, 1.0f },
		{ 0.5f, 0.5f },
		{ 0.0f, 0.0f, 1.0f },
		{ 1.0f, 1.0f, 1.0f, 1.0f }
	};

	// 外周頂点
	for (uint32_t i = 0; i < kCircleDivide; ++i) {

		float theta =
			DirectX::XM_2PI *
			static_cast<float>(i) /
			static_cast<float>(kCircleDivide);

		float s = std::sin(theta);
		float c = std::cos(theta);

		uint32_t vertexIndex = i + 1;

		float x = -s * kRadius;
		float y = c * kRadius;

		vertexData[vertexIndex] = {
			// Position
			{ x, y, 0.0f, 1.0f },

			// UV
			{
				x / (kRadius * 2.0f) + 0.5f,
				y / (kRadius * 2.0f) + 0.5f
			},

			// Normal
			{ 0.0f, 0.0f, 1.0f },

			// Color
			{ 1.0f, 1.0f, 1.0f, 1.0f }
		};
	}

	circle_.vertexResource->Unmap(0, nullptr);

	circle_.vbv.BufferLocation =
		circle_.vertexResource->GetGPUVirtualAddress();

	circle_.vbv.SizeInBytes =
		sizeof(VertexData) * vertexCount;

	circle_.vbv.StrideInBytes =
		sizeof(VertexData);


	// ========================================
	// Index
	// ========================================

	circle_.indexResource = bufferManager->CreateUploadBuffer(sizeof(uint32_t) * indexCount);
	uint32_t* indexData = nullptr;

	circle_.indexResource->Map(
		0,
		nullptr,
		reinterpret_cast<void**>(&indexData)
	);

	for (uint32_t i = 0; i < kCircleDivide; ++i) {

		uint32_t next = (i + 1) % kCircleDivide;

		indexData[i * 3 + 0] = 0;
		indexData[i * 3 + 1] = i + 1;
		indexData[i * 3 + 2] = next + 1;
	}

	circle_.indexResource->Unmap(0, nullptr);

	circle_.ibv.BufferLocation =
		circle_.indexResource->GetGPUVirtualAddress();

	circle_.ibv.SizeInBytes =
		sizeof(uint32_t) * indexCount;

	circle_.ibv.Format =
		DXGI_FORMAT_R32_UINT;
}

void Renderer::InitializeSkybox() {
	auto bufferManager = dxContext_->GetBufferManager();
	UINT sizeInBytes = sizeof(VertexData) * 24;

	// 頂点リソース
	skybox.shapeData.vertexResource = bufferManager->CreateUploadBuffer(sizeInBytes);
	// VBV
	skybox.shapeData.vbv.BufferLocation = skybox.shapeData.vertexResource->GetGPUVirtualAddress();
	skybox.shapeData.vbv.SizeInBytes = sizeInBytes;
	skybox.shapeData.vbv.StrideInBytes = sizeof(VertexData);

	// 頂点を設定
	VertexData* vertices = nullptr;
	skybox.shapeData.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&vertices));
	// 右(0,1,2),(2,1,3)
	vertices[0] = { {1.0f, 1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[1] = { {1.0f, 1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[2] = { {1.0f, -1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[3] = { {1.0f, -1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	// 左(4,5,6),(6,5,7)
	vertices[4] = { {-1.0f, 1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[5] = { {-1.0f, 1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[6] = { {-1.0f, -1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[7] = { {-1.0f, -1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	// 前(8,9,10),(10,9,11)
	vertices[8] = { {-1.0f, 1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[9] = { {1.0f, 1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[10] = { {-1.0f, -1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[11] = { {1.0f, -1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	// 後(12,13,14),(14,13,15)
	vertices[12] = { {1.0f, 1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[13] = { {-1.0f, 1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[14] = { {1.0f, -1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[15] = { {-1.0f, -1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	// 上(16,17,18),(18,17,19)
	vertices[16] = { {-1.0f, 1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[17] = { {1.0f, 1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[18] = { {-1.0f, 1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[19] = { {1.0f, 1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	// 下(20,21,22),(22,21,23)
	vertices[20] = { {-1.0f, -1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[21] = { {1.0f, -1.0f, 1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[22] = { {-1.0f, -1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };
	vertices[23] = { {1.0f, -1.0f, -1.0f, 1.0f}, {}, {}, {1.0f, 1.0f, 1.0f, 1.0f} };

	// indexリソース
	skybox.shapeData.indexResource = bufferManager->CreateUploadBuffer(sizeof(uint32_t) * 36);
	// IBV
	skybox.shapeData.ibv.BufferLocation = skybox.shapeData.indexResource->GetGPUVirtualAddress();
	skybox.shapeData.ibv.SizeInBytes = sizeof(uint32_t) * 36;
	skybox.shapeData.ibv.Format = DXGI_FORMAT_R32_UINT;
	// データ
	uint32_t* indexData = nullptr;
	skybox.shapeData.indexResource->Map(0, nullptr, reinterpret_cast<void**>(&indexData));
	indexData[0] = 0;	indexData[1] = 1;	indexData[2] = 2; indexData[3] = 1;	indexData[4] = 3;	indexData[5] = 2;
	indexData[6] = 4;	indexData[7] = 5;	indexData[8] = 6; indexData[9] = 6;	indexData[10] = 5;	indexData[11] = 7;
	indexData[12] = 8;	indexData[13] = 9;	indexData[14] = 10; indexData[15] = 10;	indexData[16] = 9;	indexData[17] = 11;
	indexData[18] = 12;	indexData[19] = 13;	indexData[20] = 14; indexData[21] = 14;	indexData[22] = 13;	indexData[23] = 15;
	indexData[24] = 16;	indexData[25] = 17;	indexData[26] = 18; indexData[27] = 18;	indexData[28] = 17;	indexData[29] = 19;
	indexData[30] = 20;	indexData[31] = 21;	indexData[32] = 22; indexData[33] = 22;	indexData[34] = 21;	indexData[35] = 23;

	// Material
	skybox.materialResource =
		bufferManager->CreateUploadBuffer(sizeof(MaterialData));

	skybox.materialResource->Map(
		0,
		nullptr,
		reinterpret_cast<void**>(&skybox.materialData));

	MaterialData data;
	data.color = { 1,1,1,1 };
	data.uvTransform = MakeIdentity4x4();
	data.enableLighting = false;
	data.useTexture = true;
	*skybox.materialData = data;

	// Transform
	skybox.transformResource =
		bufferManager->CreateUploadBuffer(
			sizeof(TransformationMatrix));

	skybox.transformResource->Map(
		0,
		nullptr,
		reinterpret_cast<void**>(&skybox.transformData));

	skybox.transformData->WVP = MakeIdentity4x4();
	skybox.transformData->World = MakeAffineMatrix(Transform({ {1000,1000,1000},{},{} }));
	skybox.transformData->WorldInverseTranspose = MakeIdentity4x4();
}

void Renderer::DrawSkybox(Texture* texture, LightManager* lightManager) {
	// Scene以外のパスではモデル以外は描画しない
	if (!IsScenePass()) { return; }
	// 行列のバッファが1つしかなく、メイン画面の描画を上書きしてしまうので、レンダーテクスチャには描かない
	if (IsRenderingToTexture()) { return; }

	skybox.transformData->WVP = skybox.transformData->World * camera_->viewMatrix_ * camera_->projectionMatrix_;

	auto cmdList = dxContext_->GetCommandListManager()->GetCommandList();
	auto pso = dxContext_->GetPipelineStateManager()->GetPSO(MainPSOType::Skybox, BlendMode::Normal);
	auto rootSig = dxContext_->GetRootSignatureManager()->GetRootSignature(RootSignatures::Skybox).Get();

	cmdList->SetPipelineState(pso);
	cmdList->SetGraphicsRootSignature(rootSig);
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	cmdList->IASetVertexBuffers(0, 1, &skybox.shapeData.vbv);
	cmdList->IASetIndexBuffer(&skybox.shapeData.ibv);
	cmdList->SetGraphicsRootConstantBufferView(0, skybox.materialResource->GetGPUVirtualAddress());
	cmdList->SetGraphicsRootConstantBufferView(1, skybox.transformResource->GetGPUVirtualAddress());
	cmdList->SetGraphicsRootDescriptorTable(2, texture->GetSRVHandle());
	// ライト(霧の設定)
	if (lightManager) {
		lightManager->Update();
		cmdList->SetGraphicsRootConstantBufferView(3, lightManager->GetLightResource()->GetGPUVirtualAddress());
	} else {
		cmdList->SetGraphicsRootConstantBufferView(3, dummyLightBuffer_->GetGPUVirtualAddress());
	}
	cmdList->DrawIndexedInstanced(36, 1, 0, 0, 0);
}

void Renderer::SetDissolveMask(D3D12_GPU_DESCRIPTOR_HANDLE handle) {
	dxContext_->SetDissolveMask(handle);
}

void Renderer::SetCamera(Camera* camera) {
	camera_ = camera;
	dxContext_->SetCamera(camera);
}

void Renderer::BeginFrame() {
	dxContext_->BeginFrame();
	textRenderer_->BeginFrame();

	perViewData_->viewProjection = camera_->viewMatrix_ * camera_->projectionMatrix_;
	perViewData_->billboardMatrix = Inverse(camera_->viewMatrix_);

	perFrameData_->deltaTime = dxContext_->GetFixFPS()->GetDeltatime();
	perFrameData_->time += perFrameData_->deltaTime;
}

void Renderer::EndFrame() {
	dxContext_->EndFrame();
}