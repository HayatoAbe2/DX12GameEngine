#include "Window.h"
#include "Engine/App/WindowConfig.h"
#include <cmath>
#pragma comment(lib, "winmm.lib")

namespace {
	// ウィンドウの枠(タイトルバーなど)の大きさ = ウィンドウ全体 - クライアント領域
	SIZE FrameSize(HWND hwnd) {
		RECT frame = { 0, 0, 0, 0 };
		AdjustWindowRectEx(&frame, DWORD(GetWindowLongPtr(hwnd, GWL_STYLE)), FALSE, DWORD(GetWindowLongPtr(hwnd, GWL_EXSTYLE)));
		return { frame.right - frame.left, frame.bottom - frame.top };
	}

	// 大きさを変えている途中のウィンドウの矩形を、クライアント領域の縦横比が WindowConfig::kAspect になるように直す
	void KeepAspect(HWND hwnd, WPARAM edge, RECT* rect) {
		const SIZE frame = FrameSize(hwnd);
		LONG clientWidth = (std::max)(LONG(rect->right - rect->left) - frame.cx, LONG(WindowConfig::kMinWidth));
		LONG clientHeight = (std::max)(LONG(rect->bottom - rect->top) - frame.cy, LONG(WindowConfig::kMinHeight));

		switch (edge) {
		case WMSZ_TOP:
		case WMSZ_BOTTOM:
			// 上下の辺を動かした: 高さに合わせて幅を決める(右に広げる)
			clientWidth = LONG(std::lround(float(clientHeight) * WindowConfig::kAspect));
			rect->right = rect->left + clientWidth + frame.cx;
			break;
		default:
			// 左右の辺・角を動かした: 幅に合わせて高さを決める
			clientHeight = LONG(std::lround(float(clientWidth) / WindowConfig::kAspect));
			if (edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT) {
				// 上の角をつかんでいるときは、上の辺を動かす
				rect->top = rect->bottom - clientHeight - frame.cy;
			} else {
				rect->bottom = rect->top + clientHeight + frame.cy;
			}
			break;
		}
	}
}

void Window::Initialize(int32_t clientWidth, int32_t clientHeight) {
	// ウィンドウプロシージャ
	wc_.lpfnWndProc = WindowProc;

	// ウィンドウクラス名
	wc_.lpszClassName = L"WindowClass";

	// インスタンスハンドル
	wc_.hInstance = GetModuleHandle(nullptr);

	// カーソル
	wc_.hCursor = LoadCursor(nullptr, IDC_ARROW);

	RECT rect{0, 0, clientWidth, clientHeight};
	AdjustWindowRectEx(
		&rect,
		WS_OVERLAPPEDWINDOW,
		FALSE,
		0
	);
	
	// ウィンドウクラスを登録
	RegisterClass(&wc_);

	hwnd_ = CreateWindow(
		wc_.lpszClassName,		// 利用するクラス名
		L"阿部隼斗_魔弾ダンダンジョン",	// タイトルバーの文字
		WS_OVERLAPPEDWINDOW,	// ウィンドウスタイル
		CW_USEDEFAULT,			// 表示X座標
		CW_USEDEFAULT,			// 表示Y座標
		rect.right - rect.left,	// ウィンドウ横幅
		rect.bottom - rect.top,	// ウィンドウ縦幅
		nullptr,				// 親ウィンドウハンドル
		nullptr,				// メニューハンドル
		wc_.hInstance,			// インスタンスハンドル
		nullptr					// オプション
	);

	ShowWindow(hwnd_, SW_SHOW);

	// タイマーの分解能を設定
	timeBeginPeriod(1); 
}


// ウィンドウプロシージャ
LRESULT CALLBACK Window::WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
#ifdef USE_IMGUI
	if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam)) {
		return true;
	}
#endif

	// メッセージに応じてゲーム固有の処理を行う
	switch (msg) {
		// 大きさを変えている途中: 縦横比を保つ
	case WM_SIZING:
		KeepAspect(hwnd, wparam, reinterpret_cast<RECT*>(lparam));
		return TRUE;

		// 小さくできる限界
	case WM_GETMINMAXINFO: {
		const SIZE frame = FrameSize(hwnd);
		MINMAXINFO* info = reinterpret_cast<MINMAXINFO*>(lparam);
		info->ptMinTrackSize.x = WindowConfig::kMinWidth + frame.cx;
		info->ptMinTrackSize.y = WindowConfig::kMinHeight + frame.cy;
		return 0;
	}

		// ウィンドウが破棄された
	case WM_DESTROY:
		// OSに対して、アプリの終了を伝える
		PostQuitMessage(0);
		return 0;
	}

	// 標準のメッセージ処理を行う
	return DefWindowProc(hwnd, msg, wparam, lparam);
}

