#include "Window.h"
#include "Engine/App/WindowConfig.h"
#include <cmath>
#pragma comment(lib, "winmm.lib")

namespace {
	// ウィンドウ表示のときのスタイル
	constexpr DWORD kWindowedStyle = WS_OVERLAPPEDWINDOW;
	// 全画面(枠なし)のときのスタイル
	constexpr DWORD kFullscreenStyle = WS_POPUP;

	// Alt キーを押しながらのキー入力か(WM_SYSKEYDOWN の lparam の 29 ビット目)
	bool IsAltDown(LPARAM lparam) { return (lparam & (LPARAM(1) << 29)) != 0; }

	// キーを押しっぱなしにしたときの繰り返し入力か(lparam の 30 ビット目 = 直前も押されていた)
	bool IsKeyRepeat(LPARAM lparam) { return (lparam & (LPARAM(1) << 30)) != 0; }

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
		kWindowedStyle,
		FALSE,
		0
	);
	
	// ウィンドウクラスを登録
	RegisterClass(&wc_);

	hwnd_ = CreateWindow(
		wc_.lpszClassName,		// 利用するクラス名
		L"阿部隼斗_魔弾ダンダンジョン",	// タイトルバーの文字
		kWindowedStyle,			// ウィンドウスタイル
		CW_USEDEFAULT,			// 表示X座標
		CW_USEDEFAULT,			// 表示Y座標
		rect.right - rect.left,	// ウィンドウ横幅
		rect.bottom - rect.top,	// ウィンドウ縦幅
		nullptr,				// 親ウィンドウハンドル
		nullptr,				// メニューハンドル
		wc_.hInstance,			// インスタンスハンドル
		nullptr					// オプション
	);

	// ウィンドウプロシージャ(static)から、このインスタンスを取り出せるようにする
	SetWindowLongPtr(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

	ShowWindow(hwnd_, SW_SHOW);

	// タイマーの分解能を設定
	timeBeginPeriod(1); 
}

void Window::ToggleFullscreen() {
	SetFullscreen(!isFullscreen_);
}

void Window::SetFullscreen(bool fullscreen) {
	if (fullscreen == isFullscreen_) { return; }

	if (fullscreen) {
		// 戻すときのために、今の位置・大きさ(最大化状態も含む)を覚えておく
		windowedPlacement_.length = sizeof(WINDOWPLACEMENT);
		GetWindowPlacement(hwnd_, &windowedPlacement_);

		// ウィンドウがあるモニターの範囲
		MONITORINFO monitor = { sizeof(MONITORINFO) };
		GetMonitorInfo(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &monitor);
		const RECT& area = monitor.rcMonitor; // タスクバーも含めたモニター全体

		// 枠をなくして、モニター全体を覆う
		// (クライアント領域 = モニターの解像度。描画バッファは DirectXContext::BeginFrame で作り直される)
		SetWindowLongPtr(hwnd_, GWL_STYLE, (GetWindowLongPtr(hwnd_, GWL_STYLE) & ~LONG_PTR(kWindowedStyle)) | kFullscreenStyle);
		SetWindowPos(hwnd_, HWND_TOP,
			area.left, area.top, area.right - area.left, area.bottom - area.top,
			SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
	} else {
		// 枠を戻して、全画面にする前の位置・大きさに戻す
		SetWindowLongPtr(hwnd_, GWL_STYLE, (GetWindowLongPtr(hwnd_, GWL_STYLE) & ~LONG_PTR(kFullscreenStyle)) | kWindowedStyle);
		SetWindowPlacement(hwnd_, &windowedPlacement_);
		SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
			SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
	}

	isFullscreen_ = fullscreen;
}

// ウィンドウプロシージャ
LRESULT CALLBACK Window::WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
#ifdef USE_IMGUI
	if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam)) {
		return true;
	}
#endif

	// メッセージに応じてゲーム固有の処理を行う
	Window* self = reinterpret_cast<Window*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

	switch (msg) {
		// F11: 全画面の切り替え
	case WM_KEYDOWN:
		if (wparam == VK_F11 && !IsKeyRepeat(lparam) && self) {
			self->ToggleFullscreen();
			return 0;
		}
		break;

		// Alt+Enter: 全画面の切り替え
		// (DXGI 標準の Alt+Enter(排他的フルスクリーン)は DirectXContext で止めている)
	case WM_SYSKEYDOWN:
		if (wparam == VK_RETURN && IsAltDown(lparam) && !IsKeyRepeat(lparam) && self) {
			self->ToggleFullscreen();
			return 0;
		}
		break;

		// Alt+キーで対応するメニューがないときの「ポーン」という音を鳴らさない
	case WM_MENUCHAR:
		return MAKELRESULT(0, MNC_CLOSE);

	case WM_SYSCOMMAND:
		// 最大化(ボタン・タイトルバーのダブルクリック)は、16:9 が崩れるので全画面に置き換える
		if ((wparam & 0xFFF0) == SC_MAXIMIZE && self) {
			self->SetFullscreen(true);
			return 0;
		}
		break;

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

