#include "PassiveUI.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Item/Passive/Passive.h"
#include "Controller.h"
#include "UI/Icons/ControlIcons.h"

PassiveUI::PassiveUI(Player* player) : player_(player) {
	dpadIcon_ = GameContext::GetInstance().Asset().LoadSprite(ControlIcons::kPadTexture);
	dpadIcon_->SetPivot({ 0.5f,0.5f });
	dpadIcon_->SetSize(kDpadIconSize);
}

void PassiveUI::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();

	// 所持中アイテム
	auto equip = player_->GetPassives();
	if (equip.empty()) return;

	// アイコン(出口のアイコンなどより手前に出すため、UIとして描く)
	for (Passive* passive : equip) {
		passive->Draw();
	}

	if (input.gamepad.IsConnected()) {
		padSelectTimer_.Update();

		// 他の入力をしたら非表示
		if ((input.gamepad.IsAnyTrigger() || Length(input.gamepad.GetLeftStick()) >= kStickDeadzone) &&
			padSelectTimer_.GetState() == TimerState::Finished) {
			isSelectShow_ = false;
		}

		// 十字キーで表示
		if (input.gamepad.IsTrigger(XINPUT_GAMEPAD_DPAD_LEFT) || input.gamepad.IsTrigger(XINPUT_GAMEPAD_DPAD_RIGHT)) {
			isSelectShow_ = true;
			padSelectTimer_.Start(kPadSelectTime);

			if (input.gamepad.IsTrigger(XINPUT_GAMEPAD_DPAD_LEFT)) {
				select_--;
			} else if (input.gamepad.IsTrigger(XINPUT_GAMEPAD_DPAD_RIGHT)) {
				select_++;
			}
		}

		select_ = std::clamp(select_, 0, int(equip.size()) - 1);

		// 十字キー左右のアイコン(押している方向を赤くする)
		if (input.gamepad.IsPress(XINPUT_GAMEPAD_DPAD_LEFT)) {
			ControlIcons::SetCell(dpadIcon_.get(), ControlIcons::kPadDpadLeft);
		} else if (input.gamepad.IsPress(XINPUT_GAMEPAD_DPAD_RIGHT)) {
			ControlIcons::SetCell(dpadIcon_.get(), ControlIcons::kPadDpadRight);
		} else {
			ControlIcons::SetCell(dpadIcon_.get(), ControlIcons::kPadDpadLeftRight);
		}
		dpadIcon_->SetSize(kDpadIconSize);
		dpadIcon_->SetPosition(equip.back()->GetSprite()->GetPosition() + Vector2{ kDpadIconGap, 0.0f });
		ctx.Render().DrawSprite(dpadIcon_.get());

		if (isSelectShow_ && equip[select_]->HasDescription()) {
			Vector2 pos = equip[select_]->GetSprite()->GetPosition();
			equip[select_]->SetDescriptionPosition(pos + kDescriptionOffset);
			equip[select_]->DrawDescription();
		}

	} else {
		for (int i = 0; i < int(equip.size()); ++i) {
			// 位置
			Vector2 itemPos = equip[i]->GetSprite()->GetPosition();
			Vector2 itemSize = equip[i]->GetSprite()->GetSize();
			AABB2D itemArea = { itemPos - itemSize / 2.0f, itemPos + itemSize / 2.0f };

			if (CheckCollision(itemArea, ctx.GetMouseUIPosition())) {
				// マウスが重なっている間表示
				if (equip[i]->HasDescription()) {
					equip[i]->SetDescriptionPosition(itemPos + kDescriptionOffset);
					equip[i]->DrawDescription();
				}
			}
		}
	}

}
