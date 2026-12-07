#pragma once
#include <format>
#include <d3d12.h>
#include <dxcapi.h>
#include <mfobjects.h>

#ifdef USE_IMGUI
#include "externals/DirectXTex/d3dx12.h"
#include "externals/imgui/imgui.h"
#include "externals/imgui/imgui_impl_dx12.h"
#include "externals/imgui/imgui_impl_win32.h"
#include "Editor/SceneEditor/GizmoCtx.h"
#endif
#include "Engine/Math/Vector2/Vector2.h"
#include "Engine/SceneObject/Transform.h"
#include "Engine/Graphics/GPUResource/SRVManager/SRVManager.h"

class ImGuiManager {
public:
	void Initialize(HWND* hwnd, ID3D12Device* device, int bufferCount, DXGI_FORMAT format, SRVManager* srvManager, ID3D12CommandQueue* cmdQueue);
	void Finalize();

	void BeginFrame();
	void EndFrame(ID3D12GraphicsCommandList* cmdList);

	void DrawSceneWindow(D3D12_GPU_DESCRIPTOR_HANDLE handle, RECT windowRect);

	Vector2 GetSceneWindowSize() { return sceneWindowSize_; }
	// シーンの画像の左上(ウィンドウのクライアント座標)
	Vector2 GetSceneImageOrigin() { return sceneImageOrigin_; }
#ifdef USE_IMGUI
	void SetGizmoCtx(const GizmoCtx& ctx) { gizmoCtx_ = ctx; }
	bool IsSceneHovered() { return isSceneHovered_; }
#endif
private:
	Vector2 sceneWindowSize_{};
	Vector2 sceneImageOrigin_{};
#ifdef USE_IMGUI
	GizmoCtx gizmoCtx_{};
	bool isSceneHovered_ = false;
	bool wasUsing_ = false;
	Transform beginTransform_;
	Transform deltaTransform_;
#endif
};
