#include "DirectXContext.h"
#include "Engine/Graphics/GPUResource/RenderTexture/RenderTexture.h"
#include "Engine/App/WindowConfig.h"
#include <Windows.h>

#include <cassert>
#include <format>
#include <dxcapi.h>
#include <mfobjects.h>
#include <numbers>

void DirectXContext::Initialize(HWND hwnd, Logger* logger) {
	HRESULT hr;
	hwnd_ = hwnd;

	// ウィンドウサイズ
	GetClientRect(hwnd, &windowRect_);
	// 最小化した状態で起動すると大きさが0になり、画面用のリソースを作れない
	// 既定の大きさで作っておく(窓を開いたときに、BeginFrame で実際の大きさに作り直される)
	if (windowRect_.right <= 0 || windowRect_.bottom <= 0) {
		windowRect_ = { 0, 0, WindowConfig::kWidth, WindowConfig::kHeight };
	}

	logger_ = logger;

	// FPS固定クラス初期化
	fixFPS_ = std::make_unique<FixFPS>();
	fixFPS_->Initialize();

	// DXGIファクトリーの生成
	hr = CreateDXGIFactory(IID_PPV_ARGS(&dxgiFactory_));
	assert(SUCCEEDED(hr));

	// デバイスマネージャー初期化
	deviceManager_ = std::make_unique<DeviceManager>();
	deviceManager_->Initialize(dxgiFactory_.Get(), logger_);

	// バッファ管理クラス
	bufferManager_ = std::make_unique<BufferManager>(deviceManager_->GetDevice().Get());
	constantBufferManager_ = std::make_unique<ConstantBufferManager>(deviceManager_->GetDevice().Get());

	// コマンドリストマネージャー初期化
	commandListManager_ = std::make_unique<CommandListManager>();
	commandListManager_->Initialize(deviceManager_.get());
	// 描画の途中でテクスチャの読み込みなどによりコマンドリストが作り直されたら、描画の設定を戻す
	commandListManager_->SetOnExecuteAndWait([this] {
		if (inFrame_) { RestoreFrameState(); }
		});

	// スワップチェーンの生成
	InitializeSwapChain(hwnd);

	// ディスクリプタヒープの初期化
	descriptorHeapManager_ = std::make_unique<DescriptorHeapManager>();
	descriptorHeapManager_->Initialize(deviceManager_->GetDevice().Get());

	// RenderTexture
	renderTextureResource_[0] = CreateRenderTextureResource();
	renderTextureResource_[1] = CreatePostEffectResource();
	sceneViewResource_ = CreateSceneViewResource();
	outlineMaskResource_ = CreateOutlineMaskResource();

	// RTV作成
	renderTargetManager_ = std::make_unique<RenderTargetManager>();
	renderTargetManager_->Initialize(swapChain_.Get(), deviceManager_->GetDevice().Get(), descriptorHeapManager_.get(), renderTextureResource_, sceneViewResource_, outlineMaskResource_);

	// SRVマネージャー
	descriptorManager_ = std::make_unique<SRVManager>();
	descriptorManager_->Initialize(descriptorHeapManager_.get(), deviceManager_->GetDevice().Get());

	// renderTextureリソース
	for (int i = 0; i < 2; ++i) {
		renderTextureSRVIndex_[i] = descriptorManager_->Allocate();
		descriptorManager_->CreateRenderTextureSRV(renderTextureSRVIndex_[i], renderTextureResource_[i]);
		descriptorManager_->GetGPUHandle(renderTextureSRVIndex_[i]);
	}

	// sceneViewリソース(デバッグ用)
	sceneViewSRVIndex_ = descriptorManager_->Allocate();
	descriptorManager_->CreateRenderTextureSRV(sceneViewSRVIndex_, sceneViewResource_);
	descriptorManager_->GetGPUHandle(sceneViewSRVIndex_);

	// アウトライン用マスクのリソース
	outlineMaskSRVIndex_ = descriptorManager_->Allocate();
	descriptorManager_->CreateRenderTextureSRV(outlineMaskSRVIndex_, outlineMaskResource_);

	renderTargetManager_->GetRenderTextureRTVHandle();
	sceneViewRTVHandle_ = renderTargetManager_->GetSceneViewRTVHandle();
	deviceManager_->GetDevice()->CreateRenderTargetView(sceneViewResource_.Get(), nullptr, sceneViewRTVHandle_);

	// DepthStencilTextureをウィンドウのサイズで作成
	depthStencilResource_ = CreateDepthStencilTextureResource(deviceManager_->GetDevice());
	// DSVの設定
	D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
	dsvDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; // Format。基本的にはResourceに合わせる
	dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D; // 2DTexture
	// DSVHeapの先頭にDSVを作る
	deviceManager_->GetDevice()->CreateDepthStencilView(depthStencilResource_.Get(), &dsvDesc, descriptorHeapManager_->GetDSVHeap()->GetCPUDescriptorHandleForHeapStart());
	// DepthのSRV
	depthTextureSRVIndex_ = descriptorManager_->Allocate();
	descriptorManager_->CreateDepthSRV(depthTextureSRVIndex_, depthStencilResource_);

	// ルートシグネチャマネージャー
	rootSignatureManager_ = std::make_unique<RootSignatureManager>();
	rootSignatureManager_->Initialize(deviceManager_->GetDevice(), logger_);

	shaderCompiler_ = std::make_unique<ShaderCompiler>();
	shaderCompiler_->Initialize();

	// Shaderをコンパイルする
	pipelineStateManager_ = std::make_unique<PipelineStateManager>();
	pipelineStateManager_->SetBlob(
		MainPSOType::Standard,
		shaderCompiler_->Compile(L"Resources/Shaders/Object3d.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Object3D.PS.hlsl", L"ps_6_0", logger_)
	);
	pipelineStateManager_->SetBlob(
		MainPSOType::Instancing,
		shaderCompiler_->Compile(L"Resources/Shaders/Instance.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Instance.PS.hlsl", L"ps_6_0", logger_)
	);
	pipelineStateManager_->SetBlob(
		MainPSOType::Sprite,
		shaderCompiler_->Compile(L"Resources/Shaders/Object3D.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Object3D.PS.hlsl", L"ps_6_0", logger_)
	);
	pipelineStateManager_->SetBlob(
		MainPSOType::Particle,
		shaderCompiler_->Compile(L"Resources/Shaders/Particle.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Particle.PS.hlsl", L"ps_6_0", logger_)
	);
	pipelineStateManager_->SetBlob(
		MainPSOType::GPUParticle,
		shaderCompiler_->Compile(L"Resources/Shaders/Particle/Particle.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Particle.PS.hlsl", L"ps_6_0", logger_)
	);
	pipelineStateManager_->SetBlob(
		MainPSOType::Primitive,
		shaderCompiler_->Compile(L"Resources/Shaders/Object3d.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Object3d.PS.hlsl", L"ps_6_0", logger_)
	);
	pipelineStateManager_->SetBlob(
		MainPSOType::Skybox,
		shaderCompiler_->Compile(L"Resources/Shaders/Skybox.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Skybox.PS.hlsl", L"ps_6_0", logger_)
	);
	pipelineStateManager_->SetGridBlob(
		shaderCompiler_->Compile(L"Resources/Shaders/Grid.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Grid.PS.hlsl", L"ps_6_0", logger_)
	);

	pipelineStateManager_->SetCopyImageBlob(
		shaderCompiler_->Compile(L"Resources/Shaders/Fullscreen.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/Fullscreen.PS.hlsl", L"ps_6_0", logger_)
	);
	pipelineStateManager_->SetSceneViewBlob(
		shaderCompiler_->Compile(L"Resources/Shaders/Fullscreen.VS.hlsl", L"vs_6_0", logger_),
		shaderCompiler_->Compile(L"Resources/Shaders/SceneView.PS.hlsl", L"ps_6_0", logger_)
	);
	// ポストエフェクト
	pipelineStateManager_->SetPostEffectPSBlob(int(PostEffectType::Grayscale), shaderCompiler_->Compile(L"Resources/Shaders/Grayscale.PS.hlsl", L"ps_6_0", logger_));
	pipelineStateManager_->SetPostEffectPSBlob(int(PostEffectType::Vignette), shaderCompiler_->Compile(L"Resources/Shaders/Vignette.PS.hlsl", L"ps_6_0", logger_));
	pipelineStateManager_->SetPostEffectPSBlob(int(PostEffectType::GaussianFilter3x3), shaderCompiler_->Compile(L"Resources/Shaders/GaussianFilter3x3.PS.hlsl", L"ps_6_0", logger_));
	pipelineStateManager_->SetPostEffectPSBlob(int(PostEffectType::BoxFilter5x5), shaderCompiler_->Compile(L"Resources/Shaders/BoxFilter5x5.PS.hlsl", L"ps_6_0", logger_));
	pipelineStateManager_->SetPostEffectPSBlob(int(PostEffectType::Outline), shaderCompiler_->Compile(L"Resources/Shaders/Outline/Outline.PS.hlsl", L"ps_6_0", logger_));
	pipelineStateManager_->SetPostEffectPSBlob(int(PostEffectType::RadialBlur), shaderCompiler_->Compile(L"Resources/Shaders/RadialBlur/RadialBlur.PS.hlsl", L"ps_6_0", logger_));
	pipelineStateManager_->SetPostEffectPSBlob(int(PostEffectType::Dissolve), shaderCompiler_->Compile(L"Resources/Shaders/Dissolve/Dissolve.PS.hlsl", L"ps_6_0", logger_));
	pipelineStateManager_->SetPostEffectPSBlob(int(PostEffectType::RandomNoise), shaderCompiler_->Compile(L"Resources/Shaders/Random/RandomNoise.PS.hlsl", L"ps_6_0", logger_));
	// CS
	pipelineStateManager_->SetSkinningComputeBlob(
		shaderCompiler_->Compile(L"Resources/Shaders/Skinning/Skinning.CS.hlsl", L"cs_6_0", logger_)
	);
	pipelineStateManager_->SetParticleInitBlob(
		shaderCompiler_->Compile(L"Resources/Shaders/Particle/InitializeParticle.CS.hlsl", L"cs_6_0", logger_)
	);
	pipelineStateManager_->SetParticleEmitBlob(
		shaderCompiler_->Compile(L"Resources/Shaders/Particle/EmitParticle.CS.hlsl", L"cs_6_0", logger_)
	);
	pipelineStateManager_->SetParticleUpdateBlob(
		shaderCompiler_->Compile(L"Resources/Shaders/Particle/UpdateParticle.CS.hlsl", L"cs_6_0", logger_)
	);

	// Outline用リソース
	outlineResource_ = bufferManager_->CreateUploadBuffer(sizeof(OutlineData));
	outlineResource_->Map(0, nullptr, reinterpret_cast<void**>(&outlineData_));

	// Time用リソース
	timeResource_ = bufferManager_->CreateUploadBuffer(sizeof(TimeData));
	timeResource_->Map(0, nullptr, reinterpret_cast<void**>(&timeData_));

	// PSOマネージャー
	pipelineStateManager_->Initialize(deviceManager_->GetDevice(), rootSignatureManager_.get());

	// 追加シェーダー管理(PSOマネージャーの初期化後に行う)
	shaderLibrary_ = std::make_unique<ShaderLibrary>();
	shaderLibrary_->Initialize(logger_, shaderCompiler_.get(), pipelineStateManager_.get());

	SetViewportAndScissor();

	imGuiManager_ = std::make_unique<ImGuiManager>();
	int index = descriptorManager_->Allocate();
	imGuiManager_->Initialize(&hwnd, deviceManager_->GetDevice().Get(),
		swapChainDesc_.BufferCount,
		renderTargetManager_->GetRTVDesc_().Format,
		GetSRVManager(),
		commandListManager_->GetCommandQueue().Get()
	);
}

void DirectXContext::Finalize() {
	commandListManager_->Wait();

	// 解放待ちのものを解放し、以降に破棄されるレンダーテクスチャは直接解放するようにする
	FlushDeferredRelease();
	deferredRelease_.reset();

	descriptorHeapManager_.reset();
	deviceManager_.reset();

	imGuiManager_->Finalize();
}

void DirectXContext::BeginFrame() {
	RECT newRect;
	GetClientRect(hwnd_, &newRect);
	// ウィンドウサイズ変更時の更新
	if ((newRect.left != windowRect_.left ||
		newRect.right != windowRect_.right ||
		newRect.top != windowRect_.top ||
		newRect.bottom != windowRect_.bottom) &&
		newRect.right > 0 &&
		newRect.bottom > 0) {
		windowRect_ = newRect;
		commandListManager_->GetCommandList()->Close();

		SetViewportAndScissor();
		commandListManager_->Wait();
		commandListManager_->Reset();
		renderTargetManager_->ReleaseSwapChainBuffers();
		for (auto& resource : renderTextureResource_) {
			resource.Reset();
		}
		outlineMaskResource_.Reset();
		depthStencilResource_.Reset();
		swapChain_->ResizeBuffers(2, UINT(windowRect_.right), UINT(windowRect_.bottom), DXGI_FORMAT_R8G8B8A8_UNORM, 0);

		// RenderTexture再生成
		renderTextureResource_[0] = CreateRenderTextureResource();
		renderTextureResource_[1] = CreatePostEffectResource();
		renderTextureState_[0] = D3D12_RESOURCE_STATE_RENDER_TARGET;
		renderTextureState_[1] = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
		sceneViewResource_ = CreateSceneViewResource();
		outlineMaskResource_ = CreateOutlineMaskResource();
		outlineMaskState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

		// DepthSRV再作成
		depthStencilResource_ = CreateDepthStencilTextureResource(deviceManager_->GetDevice());

		// RTV再生成
		renderTargetManager_->Resize(swapChain_.Get(), deviceManager_->GetDevice().Get(), renderTextureResource_, sceneViewResource_, outlineMaskResource_);

		D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
		dsvDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; // Format。基本的にはResourceに合わせる
		dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D; // 2DTexture
		deviceManager_->GetDevice()->CreateDepthStencilView(depthStencilResource_.Get(), &dsvDesc, descriptorHeapManager_->GetDSVHeap()->GetCPUDescriptorHandleForHeapStart());

		// SRV再作成
		for (int i = 0; i < 2; ++i) {
			descriptorManager_->CreateRenderTextureSRV(renderTextureSRVIndex_[i], renderTextureResource_[i]);
		}
		descriptorManager_->CreateRenderTextureSRV(sceneViewSRVIndex_, sceneViewResource_);
		descriptorManager_->CreateRenderTextureSRV(outlineMaskSRVIndex_, outlineMaskResource_);
		descriptorManager_->CreateDepthSRV(depthTextureSRVIndex_, depthStencilResource_);
	}

	descriptorManager_->PreDraw(commandListManager_->GetCommandList());

	auto cmdList = commandListManager_->GetCommandList();

	Transition(cmdList.Get(), renderTextureResource_[0].Get(), renderTextureState_[0], D3D12_RESOURCE_STATE_RENDER_TARGET);

	// 描画先のRTVとDSVを設定する
	D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = descriptorHeapManager_->GetCPUDescriptorHandle(descriptorHeapManager_->GetDSVHeap().Get(), descriptorHeapManager_->GetDSVHeapSize(), 0);
	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = renderTargetManager_->GetRenderTextureRTVHandle()[0];
	cmdList->OMSetRenderTargets(1, &rtvHandle, false, &dsvHandle);
	// 指定した色で画面全体をクリアする
	float clearColor[] = { 0.1f,0.25f,0.5f,1.0f }; // 青っぽい色。RGBAの順
	cmdList->ClearRenderTargetView(renderTargetManager_->GetRenderTextureRTVHandle()[0], clearColor, 0, nullptr);

	// 指定した深度で画面全体をクリアする
	cmdList->ClearDepthStencilView(dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

	// アウトライン用マスクを何も映っていない状態(0)にクリア
	Transition(cmdList.Get(), outlineMaskResource_.Get(), outlineMaskState_, D3D12_RESOURCE_STATE_RENDER_TARGET);
	float maskClearColor[] = { 0.0f,0.0f,0.0f,0.0f };
	cmdList->ClearRenderTargetView(renderTargetManager_->GetOutlineMaskRTVHandle(), maskClearColor, 0, nullptr);

	// フレーム開始時はScene
	currentPass_ = RenderPass::Scene;
	outlineMaskUsed_ = false;
	// 描画用のDescriptorHeapの設定
	ID3D12DescriptorHeap* descriptorHeapsRaw[] = { descriptorManager_->GetHeap().Get() };
	cmdList->SetDescriptorHeaps(1, descriptorHeapsRaw);
	// Viewportを設定
	cmdList->RSSetViewports(1, &viewport_);
	// Scissorを設定
	cmdList->RSSetScissorRects(1, &scissorRect_);

	// CBV書き込み先リセット
	constantBufferManager_->BeginFrame();

	imGuiManager_->BeginFrame();

	imGuiManager_->DrawSceneWindow(descriptorManager_->GetGPUHandle(sceneViewSRVIndex_), windowRect_);

	// ポストエフェクトリセット
	postEffects_.clear();

	inFrame_ = true;
}

void DirectXContext::EndFrame() {
	// レンダーテクスチャのEndRenderTextureの呼び忘れ
	assert(!activeRenderTexture_);
	inFrame_ = false;

	auto cmdList = commandListManager_->GetCommandList();

	PostBuffer buffer[2]{ {
		renderTextureResource_[0].Get(),
		renderTargetManager_->GetRenderTextureRTVHandle()[0],
		descriptorManager_->GetGPUHandle(renderTextureSRVIndex_[0]),
		&renderTextureState_[0]
		},{
		renderTextureResource_[1].Get(),
		renderTargetManager_->GetRenderTextureRTVHandle()[1],
		descriptorManager_->GetGPUHandle(renderTextureSRVIndex_[1]),
		&renderTextureState_[1]
		}
	};

	PostBuffer* src = &buffer[0];
	PostBuffer* dst = &buffer[1];

	// アウトライン用マスクをRTV→SRV(ポストエフェクトで読む)
	Transition(cmdList.Get(), outlineMaskResource_.Get(), outlineMaskState_, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

	// depthBarrier
	depthBarrier_.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	depthBarrier_.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	depthBarrier_.Transition.pResource = depthStencilResource_.Get();
	depthBarrier_.Transition.StateBefore = D3D12_RESOURCE_STATE_DEPTH_WRITE;
	depthBarrier_.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	cmdList->ResourceBarrier(1, &depthBarrier_);

	if (postEffects_.empty()) {
		// ポストエフェクトなし
		ApplyPostEffect(PostEffectType::None, *src, *dst);
		std::swap(src, dst);
	} else {
		// ポストエフェクト処理
		for (auto type : postEffects_) {
			ApplyPostEffect(type, *src, *dst);
			std::swap(src, dst);
		}
	}

	D3D12_RESOURCE_BARRIER barrier{};
	Transition(cmdList.Get(), src->resource, *src->state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

	// sceneViewをSRV→RTV
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = sceneViewResource_.Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
	cmdList->ResourceBarrier(1, &barrier);

	cmdList->OMSetRenderTargets(1, &sceneViewRTVHandle_, false, nullptr);
	cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	cmdList->SetGraphicsRootSignature(rootSignatureManager_->GetRootSignature(RootSignatures::Fullscreen).Get());
	cmdList->SetPipelineState(pipelineStateManager_->GetSceneViewPSO());
	cmdList->SetGraphicsRootDescriptorTable(0, src->srv);
	cmdList->DrawInstanced(3, 1, 0, 0);

	// depthBarrier
	depthBarrier_.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	depthBarrier_.Transition.StateAfter = D3D12_RESOURCE_STATE_DEPTH_WRITE;
	cmdList->ResourceBarrier(1, &depthBarrier_);

	// sceneViewをRTV>SRV
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = sceneViewResource_.Get();
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	cmdList->ResourceBarrier(1, &barrier);

	// これから書き込むバックバッファのインデックスを取得
	backBufferIndex_ = swapChain_->GetCurrentBackBufferIndex();
	// TransitionBarrierの設定
	// バリアはTransition
	swapChainBarrier_.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	// Noneにしておく
	swapChainBarrier_.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	// バリアを張る対象のリソース。現存のバックバッファに対して行う
	swapChainBarrier_.Transition.pResource = renderTargetManager_->GetSwapChainResource(backBufferIndex_).Get();
	// 遷移前(現存)のResourceState
	swapChainBarrier_.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	// 遷移後のResourceState
	swapChainBarrier_.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
	// TransitionBarrierを張る
	assert(renderTargetManager_->GetSwapChainResource(backBufferIndex_));

	cmdList->ResourceBarrier(1, &swapChainBarrier_);

	// 描画先のRTVとDSVを設定する
	D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = descriptorHeapManager_->GetCPUDescriptorHandle(descriptorHeapManager_->GetDSVHeap().Get(), descriptorHeapManager_->GetDSVHeapSize(), 0);
	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = renderTargetManager_->GetRTVHandle(backBufferIndex_);
	cmdList->OMSetRenderTargets(1, &rtvHandle, false, &dsvHandle);
	// 指定した色で画面全体をクリアする
	float clearColor[] = { 0.1f,0.25f,0.5f,1.0f }; // 青っぽい色。RGBAの順
	cmdList->ClearRenderTargetView(renderTargetManager_->GetRTVHandle(backBufferIndex_), clearColor, 0, nullptr);
	// 描画用のDescriptorHeapの設定
	ID3D12DescriptorHeap* descriptorHeapsRaw[] = { descriptorManager_->GetHeap().Get() };
	cmdList->SetDescriptorHeaps(1, descriptorHeapsRaw);
	// Viewportを設定
	cmdList->RSSetViewports(1, &viewport_);
	// Scissorを設定
	cmdList->RSSetScissorRects(1, &scissorRect_);

	// SceneViewをコピー
	cmdList->SetGraphicsRootSignature(rootSignatureManager_->GetRootSignature(RootSignatures::Fullscreen).Get());
	cmdList->SetPipelineState(pipelineStateManager_->GetSceneViewPSO());
	cmdList->SetGraphicsRootDescriptorTable(0, descriptorManager_->GetGPUHandle(sceneViewSRVIndex_));
	cmdList->DrawInstanced(3, 1, 0, 0);

	imGuiManager_->EndFrame(commandListManager_->GetCommandList().Get());

	// 今回はRenderTargetからPresentにする
	swapChainBarrier_.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	swapChainBarrier_.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	// TransitionBarrierを張る
	commandListManager_->GetCommandList()->ResourceBarrier(1, &swapChainBarrier_);

	// コマンドリストの内容を確定させる。すべてのコマンドを積んでからCloseすること
	commandListManager_->Wait();
	HRESULT hr = commandListManager_->GetCommandList()->Close();
	assert(SUCCEEDED(hr));

	// GPUにコマンドリストの実行を行わせる
	Microsoft::WRL::ComPtr<ID3D12CommandList> commandLists[] = { commandListManager_->GetCommandList().Get() };
	commandListManager_->GetCommandQueue()->ExecuteCommandLists(1, commandLists->GetAddressOf());

	// GPUとOSに画面の交換を行うよう通知する
	swapChain_->Present(1, 0);

	commandListManager_->Wait();
	commandListManager_->Reset();

	// GPUの処理が終わったので、解放予約したディスクリプタを再利用可能にする
	descriptorManager_->FlushPendingFree();
	FlushDeferredRelease();

	fixFPS_->Update();
}

void DirectXContext::BeginRenderTexture(RenderTexture* renderTexture, bool clear) {
	assert(renderTexture && renderTexture->GetColorResource());
	// 入れ子にはしない(先にEndRenderTextureを呼ぶ)
	assert(!activeRenderTexture_);
	activeRenderTexture_ = renderTexture;

	auto cmdList = commandListManager_->GetCommandList();

	// SRV→RTV
	Transition(cmdList.Get(), renderTexture->GetColorResource(), renderTexture->GetColorState(), D3D12_RESOURCE_STATE_RENDER_TARGET);

	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = renderTexture->GetRTVHandle();
	D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = renderTexture->GetDSVHandle();
	cmdList->OMSetRenderTargets(1, &rtvHandle, false, &dsvHandle);
	if (clear) {
		const Vector4& color = renderTexture->GetClearColor();
		float clearColor[] = { color.x, color.y, color.z, color.w };
		cmdList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);
		cmdList->ClearDepthStencilView(dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
	}

	// ビューポート・シザーをレンダーテクスチャのサイズに
	cmdList->RSSetViewports(1, &renderTexture->GetViewport());
	cmdList->RSSetScissorRects(1, &renderTexture->GetScissorRect());
}

void DirectXContext::EndRenderTexture() {
	assert(activeRenderTexture_);
	auto cmdList = commandListManager_->GetCommandList();

	// RTV→SRV(この後、スプライトやImGuiで表示できるようにする)
	Transition(cmdList.Get(), activeRenderTexture_->GetColorResource(), activeRenderTexture_->GetColorState(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	activeRenderTexture_ = nullptr;

	// メイン画面の描画先(切り替え前のパス)に戻す
	BeginPass(currentPass_);
	cmdList->RSSetViewports(1, &viewport_);
	cmdList->RSSetScissorRects(1, &scissorRect_);
}

void DirectXContext::RestoreFrameState() {
	auto cmdList = commandListManager_->GetCommandList();

	// 描画用のDescriptorHeap
	ID3D12DescriptorHeap* descriptorHeapsRaw[] = { descriptorManager_->GetHeap().Get() };
	cmdList->SetDescriptorHeaps(1, descriptorHeapsRaw);

	if (activeRenderTexture_) {
		// レンダーテクスチャに描画中
		D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = activeRenderTexture_->GetRTVHandle();
		D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = activeRenderTexture_->GetDSVHandle();
		cmdList->OMSetRenderTargets(1, &rtvHandle, false, &dsvHandle);
		cmdList->RSSetViewports(1, &activeRenderTexture_->GetViewport());
		cmdList->RSSetScissorRects(1, &activeRenderTexture_->GetScissorRect());
	} else {
		// メイン画面の現在のパス
		BeginPass(currentPass_);
		cmdList->RSSetViewports(1, &viewport_);
		cmdList->RSSetScissorRects(1, &scissorRect_);
	}
}

void DirectXContext::FlushDeferredRelease() {
	if (!deferredRelease_) { return; }
	deferredRelease_->resources.clear();
	for (uint32_t index : deferredRelease_->rtvIndices) {
		descriptorHeapManager_->FreeRTV(index);
	}
	for (uint32_t index : deferredRelease_->dsvIndices) {
		descriptorHeapManager_->FreeDSV(index);
	}
	deferredRelease_->rtvIndices.clear();
	deferredRelease_->dsvIndices.clear();
}

void DirectXContext::BeginPass(RenderPass pass, bool clear) {
	// レンダーテクスチャに描画中は切り替えない(EndRenderTextureでメイン画面に戻す)
	if (activeRenderTexture_) { return; }

	auto cmdList = commandListManager_->GetCommandList();

	// 深度は全パス共通
	D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = descriptorHeapManager_->GetCPUDescriptorHandle(descriptorHeapManager_->GetDSVHeap().Get(), descriptorHeapManager_->GetDSVHeapSize(), 0);

	switch (pass) {
	case RenderPass::Scene: {
		Transition(cmdList.Get(), renderTextureResource_[0].Get(), renderTextureState_[0], D3D12_RESOURCE_STATE_RENDER_TARGET);
		D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = renderTargetManager_->GetRenderTextureRTVHandle()[0];
		cmdList->OMSetRenderTargets(1, &rtvHandle, false, &dsvHandle);
		if (clear) {
			float clearColor[] = { 0.1f,0.25f,0.5f,1.0f }; // 青っぽい色。RGBAの順
			cmdList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);
			cmdList->ClearDepthStencilView(dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
		}
		break;
	}
	case RenderPass::OutlineMask: {
		outlineMaskUsed_ = true;
		Transition(cmdList.Get(), outlineMaskResource_.Get(), outlineMaskState_, D3D12_RESOURCE_STATE_RENDER_TARGET);
		D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = renderTargetManager_->GetOutlineMaskRTVHandle();
		cmdList->OMSetRenderTargets(1, &rtvHandle, false, &dsvHandle);
		if (clear) {
			float maskClearColor[] = { 0.0f,0.0f,0.0f,0.0f };
			cmdList->ClearRenderTargetView(rtvHandle, maskClearColor, 0, nullptr);
		}
		break;
	}
	}

	currentPass_ = pass;
}

void DirectXContext::ApplyPostEffect(PostEffectType type, const PostBuffer& src, const PostBuffer& dst) {
	auto cmd = commandListManager_->GetCommandList();

	// RTV→SRV
	Transition(cmd.Get(), src.resource, *src.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	// SRV→RTV
	Transition(cmd.Get(), dst.resource, *dst.state, D3D12_RESOURCE_STATE_RENDER_TARGET);

	cmd->OMSetRenderTargets(1, &dst.rtv, false, nullptr);
	cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	cmd->SetGraphicsRootSignature(rootSignatureManager_->GetRootSignature(RootSignatures::Fullscreen).Get());

	// 描画用のDescriptorHeapの設定
	ID3D12DescriptorHeap* descriptorHeapsRaw[] = { descriptorManager_->GetHeap().Get() };
	cmd->SetDescriptorHeaps(1, descriptorHeapsRaw);

	if (type == PostEffectType::None) {
		cmd->SetPipelineState(pipelineStateManager_->GetCopyImagePSO());
	} else {
		cmd->SetPipelineState(pipelineStateManager_->GetPostEffectPSO(int(type)));
	}

	// 入力テクスチャ
	cmd->SetGraphicsRootDescriptorTable(0, src.srv); // Outlineだけ深度を渡す 

	switch (type) {
	case PostEffectType::Outline:
		cmd->SetGraphicsRootDescriptorTable(1, descriptorManager_->GetGPUHandle(depthTextureSRVIndex_));
		outlineData_->projectionInverse = Inverse(camera_->projectionMatrix_);
		cmd->SetGraphicsRootConstantBufferView(2, outlineResource_->GetGPUVirtualAddress());
		// キャラクターのマスク
		cmd->SetGraphicsRootDescriptorTable(3, descriptorManager_->GetGPUHandle(outlineMaskSRVIndex_));
		break;
	case PostEffectType::Dissolve:
		cmd->SetGraphicsRootDescriptorTable(1, dissolveMaskHandle_);
		break;
	case PostEffectType::RandomNoise:
		timeData_->time += 1.0f / 60.0f;
		cmd->SetGraphicsRootConstantBufferView(2, timeResource_->GetGPUVirtualAddress());
		break;
	default:
		break;
	}

	cmd->DrawInstanced(3, 1, 0, 0);
}

void DirectXContext::InitializeSwapChain(HWND hwnd) {
	HRESULT hr;
	swapChainDesc_.Width = windowRect_.right;						// 画面の幅。ウィンドウのクライアント領域を同じものにしておく
	swapChainDesc_.Height = windowRect_.bottom;					// 画面の高さ。ウィンドウのクライアント領域を同じものにしておく
	swapChainDesc_.Format = DXGI_FORMAT_R8G8B8A8_UNORM;				// 色の形式
	swapChainDesc_.SampleDesc.Count = 1;							// マルチサンプルしない
	swapChainDesc_.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;	// 描画のターゲットとして利用する
	swapChainDesc_.BufferCount = 2;									// ダブルバッファ
	swapChainDesc_.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;		// モニタにうつしたら、中身を破棄
	// コマンドキュー、ウィンドウハンドル、設定を渡して生成する
	hr = dxgiFactory_->CreateSwapChainForHwnd(commandListManager_->GetCommandQueue().Get(), hwnd, &swapChainDesc_, nullptr, nullptr, reinterpret_cast<IDXGISwapChain1**>(swapChain_.GetAddressOf()));
	assert(SUCCEEDED(hr));

	// DXGI 標準の Alt+Enter(排他的フルスクリーンへの切り替え)を止める
	// Alt+Enter は Window 側で枠なし全画面の切り替えに使う
	hr = dxgiFactory_->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
	assert(SUCCEEDED(hr));
}

Microsoft::WRL::ComPtr<ID3D12Resource> DirectXContext::CreateRenderTextureResource() {
	HRESULT hr;

	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = windowRect_.right;
	resourceDesc.Height = windowRect_.bottom;
	resourceDesc.MipLevels = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

	// 利用するHeapの設定
	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;	// VRAM上に作る

	// クリア設定
	D3D12_CLEAR_VALUE clearValue{};
	Vector4 clearColor = { 0.1f,0.25f,0.5f,1.0f };
	clearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	clearValue.Color[0] = clearColor.x;
	clearValue.Color[1] = clearColor.y;
	clearValue.Color[2] = clearColor.z;
	clearValue.Color[3] = clearColor.w;

	// Resourceの生成
	Microsoft::WRL::ComPtr<ID3D12Resource> resource = nullptr;
	hr = deviceManager_->GetDevice()->CreateCommittedResource(
		&heapProperties,
		D3D12_HEAP_FLAG_NONE,
		&resourceDesc,
		D3D12_RESOURCE_STATE_RENDER_TARGET,
		&clearValue, // Clear最適値
		IID_PPV_ARGS(&resource));
	assert(SUCCEEDED(hr));

	return resource;
}

Microsoft::WRL::ComPtr<ID3D12Resource> DirectXContext::CreatePostEffectResource() {
	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = windowRect_.right;
	resourceDesc.Height = windowRect_.bottom;
	resourceDesc.MipLevels = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;

	D3D12_CLEAR_VALUE clearValue{};
	clearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	clearValue.Color[0] = 0.0f;
	clearValue.Color[1] = 0.0f;
	clearValue.Color[2] = 0.0f;
	clearValue.Color[3] = 1.0f;

	Microsoft::WRL::ComPtr<ID3D12Resource> resource;

	HRESULT hr =
		deviceManager_->GetDevice()->CreateCommittedResource(
			&heapProperties,
			D3D12_HEAP_FLAG_NONE,
			&resourceDesc,
			D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
			&clearValue,
			IID_PPV_ARGS(&resource));

	assert(SUCCEEDED(hr));

	return resource;
}

Microsoft::WRL::ComPtr<ID3D12Resource> DirectXContext::CreateOutlineMaskResource() {
	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = windowRect_.right;
	resourceDesc.Height = windowRect_.bottom;
	resourceDesc.MipLevels = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;	// 通常のPSOと同じ形式にして、そのまま描画できるようにする
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;

	D3D12_CLEAR_VALUE clearValue{};
	clearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	clearValue.Color[0] = 0.0f;
	clearValue.Color[1] = 0.0f;
	clearValue.Color[2] = 0.0f;
	clearValue.Color[3] = 0.0f;

	Microsoft::WRL::ComPtr<ID3D12Resource> resource;

	HRESULT hr =
		deviceManager_->GetDevice()->CreateCommittedResource(
			&heapProperties,
			D3D12_HEAP_FLAG_NONE,
			&resourceDesc,
			D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
			&clearValue,
			IID_PPV_ARGS(&resource));

	assert(SUCCEEDED(hr));

	return resource;
}

Microsoft::WRL::ComPtr<ID3D12Resource> DirectXContext::CreateSceneViewResource() {
	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = windowRect_.right;
	resourceDesc.Height = windowRect_.bottom;
	resourceDesc.MipLevels = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;

	D3D12_CLEAR_VALUE clearValue{};
	clearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	clearValue.Color[0] = 0.0f;
	clearValue.Color[1] = 0.0f;
	clearValue.Color[2] = 0.0f;
	clearValue.Color[3] = 1.0f;

	Microsoft::WRL::ComPtr<ID3D12Resource> resource;

	HRESULT hr =
		deviceManager_->GetDevice()->CreateCommittedResource(
			&heapProperties,
			D3D12_HEAP_FLAG_NONE,
			&resourceDesc,
			D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
			&clearValue,
			IID_PPV_ARGS(&resource));

	assert(SUCCEEDED(hr));

	return resource;
}



Microsoft::WRL::ComPtr<ID3D12Resource> DirectXContext::CreateDepthStencilTextureResource(
	const Microsoft::WRL::ComPtr<ID3D12Device>& device) {

	// 生成するResourceの設定
	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = windowRect_.right;							// Textureの幅
	resourceDesc.Height = windowRect_.bottom;						// Textureの高さ
	resourceDesc.MipLevels = 1;										// mipmapの数
	resourceDesc.DepthOrArraySize = 1;								// 奥行き or 配列Textureの配列数
	resourceDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;			// DepthStencilとして利用可能なフォーマット
	resourceDesc.SampleDesc.Count = 1;								// サンプル数(1固定)
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;	// 2次元
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;	// DepthStencilとして使う通知

	// 利用するHeapの設定
	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;	// VRAM上に作る

	// 深度値のクリア設定
	D3D12_CLEAR_VALUE depthClearValue{};
	depthClearValue.DepthStencil.Depth = 1.0f;	// 1.0f(最大値)でクリア
	depthClearValue.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;	// フォーマット。Resourceと合わせる

	// Resourceの生成
	Microsoft::WRL::ComPtr<ID3D12Resource> resource = nullptr;
	HRESULT hr = device->CreateCommittedResource(
		&heapProperties,					// Heapの設定
		D3D12_HEAP_FLAG_NONE,				// Heapの特殊な設定。特になし。	
		&resourceDesc,						// Resourceの設定
		D3D12_RESOURCE_STATE_DEPTH_WRITE,	// 深度値を書き込む状態にしておく
		&depthClearValue,					// Clear最適値
		IID_PPV_ARGS(&resource));			// 作成するResourceポインタへのポインタ
	assert(SUCCEEDED(hr));

	return resource;
}

void DirectXContext::SetViewportAndScissor() {
	// クライアント領域のサイズと一緒にして画面全体に表示
	viewport_.Width = float(windowRect_.right);
	viewport_.Height = float(windowRect_.bottom);
	viewport_.TopLeftX = 0;
	viewport_.TopLeftY = 0;
	viewport_.MinDepth = 0.0f;
	viewport_.MaxDepth = 1.0f;

	// シザー矩形
	// 基本的にビューポートと同じ矩形が構成されるようにする
	scissorRect_.left = 0;
	scissorRect_.right = windowRect_.right;
	scissorRect_.top = 0;
	scissorRect_.bottom = windowRect_.bottom;
}

void DirectXContext::Transition(ID3D12GraphicsCommandList* cmd, ID3D12Resource* resource, D3D12_RESOURCE_STATES& current, D3D12_RESOURCE_STATES next) {
	if (current == next) return;

	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = resource;
	barrier.Transition.StateBefore = current;
	barrier.Transition.StateAfter = next;
	cmd->ResourceBarrier(1, &barrier);
	current = next;
}