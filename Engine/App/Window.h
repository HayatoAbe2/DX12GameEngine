#pragma once
#include <Windows.h>
#include "../../externals/imgui/imgui.h"
#include "../../externals/imgui/imgui_impl_win32.h"
#include <cstdint>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

class Window {
public:
	void Initialize(int32_t clientWidth, int32_t clientHeight);
	HWND GetHwnd() const { return hwnd_; }
	HINSTANCE GetInstance() const { return wc_.hInstance; }

	/// <summary>
	/// 全画面(枠なしウィンドウ)とウィンドウ表示を切り替える
	/// F11 / Alt+Enter / 最大化ボタンからも呼ばれる
	/// </summary>
	void ToggleFullscreen();

	/// <summary>
	/// 全画面(枠なしウィンドウ)を設定する
	/// </summary>
	void SetFullscreen(bool fullscreen);

	bool IsFullscreen() const { return isFullscreen_; }

private:
	static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

	HWND hwnd_ = nullptr;
	WNDCLASS wc_ = {};

	// 全画面中か
	bool isFullscreen_ = false;
	// 全画面にする前のウィンドウの位置・大きさ・最大化状態(戻すときに使う)
	WINDOWPLACEMENT windowedPlacement_ = { sizeof(WINDOWPLACEMENT) };
};
