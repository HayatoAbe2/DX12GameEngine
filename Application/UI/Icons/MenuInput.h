#pragma once
#include "GameCommon.h"

/// <summary>
/// メニュー操作の入力(キーボード・ゲームパッド)
/// ポーズメニュー・リザルトで共通に使う。押した瞬間だけ反応する
/// </summary>
namespace MenuInput {

	namespace detail {
		// スティックを倒した瞬間だけ反応させる(-1/0/1)
		inline int StickTrigger(float value, int& prev) {
			constexpr float kThreshold = 0.6f;
			int now = value > kThreshold ? 1 : (value < -kThreshold ? -1 : 0);
			int result = (now != 0 && now != prev) ? now : 0;
			prev = now;
			return result;
		}
	}

	// 上下(上:-1 下:+1)
	inline int Vertical() {
		auto& input = GameContext::GetInstance().Input();
		static int prevStick = 0;
		int stick = detail::StickTrigger(input.gamepad.GetLeftStick().y, prevStick);
		if (input.keyboard.IsTrigger(DIK_UP) || input.keyboard.IsTrigger(DIK_W) ||
			input.gamepad.IsTrigger(XINPUT_GAMEPAD_DPAD_UP) || stick > 0) {
			return -1;
		}
		if (input.keyboard.IsTrigger(DIK_DOWN) || input.keyboard.IsTrigger(DIK_S) ||
			input.gamepad.IsTrigger(XINPUT_GAMEPAD_DPAD_DOWN) || stick < 0) {
			return 1;
		}
		return 0;
	}

	// 左右(左:-1 右:+1)
	inline int Horizontal() {
		auto& input = GameContext::GetInstance().Input();
		static int prevStick = 0;
		int stick = detail::StickTrigger(input.gamepad.GetLeftStick().x, prevStick);
		if (input.keyboard.IsTrigger(DIK_LEFT) || input.keyboard.IsTrigger(DIK_A) ||
			input.gamepad.IsTrigger(XINPUT_GAMEPAD_DPAD_LEFT) || stick < 0) {
			return -1;
		}
		if (input.keyboard.IsTrigger(DIK_RIGHT) || input.keyboard.IsTrigger(DIK_D) ||
			input.gamepad.IsTrigger(XINPUT_GAMEPAD_DPAD_RIGHT) || stick > 0) {
			return 1;
		}
		return 0;
	}

	// 決定
	inline bool Confirm() {
		auto& input = GameContext::GetInstance().Input();
		return input.keyboard.IsTrigger(DIK_SPACE) || input.keyboard.IsTrigger(DIK_RETURN) ||
			input.gamepad.IsTrigger(XINPUT_GAMEPAD_A);
	}

	// 戻る
	inline bool Cancel() {
		auto& input = GameContext::GetInstance().Input();
		return input.keyboard.IsTrigger(DIK_ESCAPE) || input.gamepad.IsTrigger(XINPUT_GAMEPAD_B);
	}

	// ポーズの開け閉め
	inline bool PauseToggle() {
		auto& input = GameContext::GetInstance().Input();
		return input.keyboard.IsTrigger(DIK_ESCAPE) || input.gamepad.IsTrigger(XINPUT_GAMEPAD_START);
	}

	// マウスの左クリック
	inline bool Click() {
		return GameContext::GetInstance().Input().mouse.IsTrigger(MouseButton::Left);
	}

	// マウスが矩形(左上・大きさ)の中にあるか
	inline bool MouseIn(const Vector2& leftTop, const Vector2& size) {
		Vector2 m = GameContext::GetInstance().GetMouseUIPosition(); // UI座標(ウィンドウの大きさを変えても合う)
		return m.x >= leftTop.x && m.x <= leftTop.x + size.x && m.y >= leftTop.y && m.y <= leftTop.y + size.y;
	}

	// マウスが動いたか(動いたときだけマウスで選択を変える)
	inline bool MouseMoved() {
		Vector3 move = GameContext::GetInstance().Input().mouse.GetMouseMove();
		return move.x != 0.0f || move.y != 0.0f;
	}
}
