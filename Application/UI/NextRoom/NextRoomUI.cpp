#include "NextRoomUI.h"
#include "Map/FloorManager/FloorManager.h"
#include "Map/FloorConfig.h"
#include "Objects/Character/Player/Player.h"
#include "Effect/EffectManager.h"
#include <algorithm>
#include <cmath>
#include <format>
#include "UI/UIStyle.h"

namespace {
	const std::string kIconDirectory = "Resources/Images/UI/Icons/";

	// 行ベクトル × 行列(w で割らない)。カメラと同じ面(w = 0)や後ろ(w < 0)の点も、呼び出し側で扱えるようにする
	Vector4 ToClip(const Vector4& v, const Matrix4x4& m) {
		return {
			v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0] + v.w * m.m[3][0],
			v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1] + v.w * m.m[3][1],
			v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2] + v.w * m.m[3][2],
			v.x * m.m[0][3] + v.y * m.m[1][3] + v.z * m.m[2][3] + v.w * m.m[3][3],
		};
	}
}

NextRoomUI::NextRoomUI(FloorManager* floorManager, Player* player)
	: floorManager_(floorManager), player_(player) {
}

void NextRoomUI::SetIcon(std::unique_ptr<Sprite>& sprite, std::string& current, const std::string& name) {
	if (sprite && current == name) { return; }
	sprite = GameContext::GetInstance().Asset().LoadSprite(kIconDirectory + name + ".png");
	sprite->SetPivot({ 0.5f,0.5f });
	current = name;
}

void NextRoomUI::RoomIconOf(RoomType type, std::string& name, Vector4& color) {
	name = "dice_question";
	color = kWhite;
	switch (type) {
	case RoomType::Elite:
		color = kEliteColor;
		[[fallthrough]];
	case RoomType::Combat:
		name = "sword";
		break;
	case RoomType::Boss:
		name = "skull";
		color = kBossColor;
		break;
	case RoomType::Shop:
		name = "pouch";
		break;
	case RoomType::Goal:
		name = "flag_triangle";
		break;
	case RoomType::Tutorial:
		name = "weapon"; // 武器の扱いを練習する部屋
		break;
	default:
		break;
	}
}

std::string NextRoomUI::RewardLabelOf(const RewardPlan& reward) {
	switch (reward.type) {
	case RewardType::Money:
		return reward.amount > 0 ? std::format("お金 {}", reward.amount) : std::string("お金");
	case RewardType::Weapon:
		switch (reward.rarity) {
		case Rarity::Rare:      return "武器(レア)";
		case Rarity::Epic:      return "武器(エピック)";
		case Rarity::Legendary: return "武器(レジェンド)";
		default:                return "武器";
		}
	case RewardType::Passive:
		return "パッシブアイテム";
	case RewardType::Heal:
		return std::format("回復 {}%", int(std::lround(kHealRewardRate * 100.0f)));
	default:
		return "";
	}
}

Vector4 NextRoomUI::RewardColorOf(const RewardPlan& reward) {
	if (reward.type == RewardType::Heal) {
		return EffectManager::kHealColor;
	}
	if (reward.type == RewardType::Weapon) {
		switch (reward.rarity) {
		case Rarity::Rare:      return { 0.4f, 0.6f, 1.0f, 1 };
		case Rarity::Epic:      return { 0.7f, 0.4f, 1.0f, 1 };
		case Rarity::Legendary: return { 1.0f, 0.8f, 0.2f, 1 };
		default: break;
		}
	}
	return kWhite;
}

float NextRoomUI::SmoothStep(float edge0, float edge1, float x) {
	float t = std::clamp((x - edge0) / (std::max)(edge1 - edge0, kEpsilon), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

void NextRoomUI::Update() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();
	auto camera = render.GetCamera();
	const Matrix4x4 viewProjection = camera->viewMatrix_ * camera->projectionMatrix_;
	// ウィンドウ全体が映っている範囲(UI座標)。位置はこの範囲の左上からで計算し、最後に左上を足す
	const WindowConfig::UIRect screen = ctx.GetUIVisibleRect();
	const Vector2 window = screen.size;
	const Vector2 center = window * 0.5f;

	auto connectors = floorManager_->GetConnector();
	markers_.resize(connectors.size());

	// プレイヤーの位置(水平)
	Vector2 playerPos = { 0.0f,0.0f };
	if (player_) {
		Vector3 t = player_->GetTransform().translate;
		playerPos = { t.x, t.z };
	}

	for (size_t i = 0; i < connectors.size(); ++i) {
		Marker& m = markers_[i];
		const Room* room = connectors[i].connectedRoom;
		static const RoomPlan kNoPlan;
		const RoomPlan& plan = room ? room->plan : kNoPlan;

		// ---- アイコン ----
		// つながる部屋がない = 最後の部屋(ボス)の出口。旗のアイコンで「クリア」と出す
		std::string roomIconName;
		Vector4 roomColor;
		if (room) {
			RoomIconOf(room->type, roomIconName, roomColor);
		} else {
			roomIconName = "flag_triangle";
			roomColor = kWhite;
		}
		SetIcon(m.roomIcon, m.roomIconName, roomIconName);
		m.roomIcon->SetColor(roomColor);

		// 報酬の表示(ボス部屋は出さない)
		m.hasReward = room && plan.planned && plan.reward.type != RewardType::None && room->type != RoomType::Boss;
		if (m.hasReward) {
			std::string rewardIconName = "item";
			switch (plan.reward.type) {
			case RewardType::Money:   rewardIconName = "coin";   break;
			case RewardType::Weapon:  rewardIconName = "weapon"; break;
			case RewardType::Passive: rewardIconName = "item";   break;
			case RewardType::Heal:    rewardIconName = "heart";  break;
			default: break;
			}
			SetIcon(m.rewardIcon, m.rewardIconName, rewardIconName);
			m.rewardIcon->SetColor(RewardColorOf(plan.reward));
		}

		// ---- 文字 ----
		m.roomLabel = room ? RoomTypeLabel(room->type) : "クリア";
		m.rewardLabel = m.hasReward ? RewardLabelOf(plan.reward) : std::string();
		m.difficulty = (room && room->type == RoomType::Combat && plan.planned) ? plan.difficulty : kNoDifficulty;

		// ---- 画面上の位置 ----
		Vector2 worldPos = (connectors[i].collider.min + connectors[i].collider.max) / 2.0f;
		Vector4 clipPos = ToClip(Vector4(worldPos.x, kMarkerHeight, worldPos.y, 1.0f), viewProjection);

		// カメラの後ろにあるときは方向が反転するので戻す
		float w = clipPos.w;
		if (std::abs(w) < kEpsilon) { w = kEpsilon; }
		Vector2 ndc = { clipPos.x / w, clipPos.y / w };
		if (clipPos.w < 0.0f) { ndc = { -ndc.x, -ndc.y }; }

		Vector2 pos;
		pos.x = (ndc.x + 1.0f) * 0.5f * window.x;
		pos.y = (1.0f - ndc.y) * 0.5f * window.y;

		const bool offScreen = clipPos.w <= 0.0f ||
			pos.x < 0.0f || pos.x > window.x || pos.y < 0.0f || pos.y > window.y;

		// ---- 距離で表示を切り替え ----
		float distance = Length(worldPos - playerPos);
		if (offScreen) {
			// 遠距離(画面外): 小さくアイコンと星だけ
			m.scale = kMinScale;
			m.labelAlpha = 0.0f;
		} else {
			// 近づくほど通常の大きさに近づく
			float farRate = SmoothStep(kFullSizeDistance, kSmallDistance, distance);
			m.scale = 1.0f + (kMinScale - 1.0f) * farRate;
			// 近距離で名前
			m.labelAlpha = 1.0f - SmoothStep(kLabelDistance - kFadeRange, kLabelDistance, distance);
		}

		// ---- 画面内に収める(画面外なら画面端に寄せる) ----
		// 報酬アイコンまで含めて収まるように下側は余白を足す
		float marginTop = kScreenMargin;
		float marginBottom = kScreenMargin + (m.hasReward ? kRewardOffset.y * m.scale : 0.0f);
		float marginX = kScreenMargin;

		Vector2 direction = pos - center;
		float limitX = center.x - marginX;
		float limitY = (direction.y < 0.0f) ? center.y - marginTop : center.y - marginBottom;
		float scaleX = limitX / (std::max)(std::abs(direction.x), kEpsilon);
		float scaleY = limitY / (std::max)(std::abs(direction.y), kEpsilon);
		float fit = (std::min)({ scaleX, scaleY, 1.0f });
		pos = center + direction * fit;

		// 画面の右寄りなら文字はアイコンの左に出す
		m.textOnLeft = pos.x > window.x * kTextOnLeftRate;

		// UI座標へ
		pos = pos + screen.origin;
		m.pos = pos;

		// ---- スプライトに反映 ----
		float roomSize = kIconSize * m.scale;
		m.roomIcon->SetSize({ roomSize, roomSize });
		m.roomIcon->SetPosition(pos);
		if (m.hasReward) {
			float rewardSize = kRewardIconSize * m.scale;
			m.rewardIcon->SetSize({ rewardSize, rewardSize });
			m.rewardIcon->SetPosition(pos + kRewardOffset * m.scale);
		}
	}
}

void NextRoomUI::Draw() {
	// 戦闘中(バリアが張られている間)は出さない
	if (IsBarrierActive(floorManager_->GetCurrentRoomState())) { return; }

	auto& render = GameContext::GetInstance().Render();

	// ---- アイコン ----
	for (auto& m : markers_) {
		if (m.roomIcon) { render.DrawSprite(m.roomIcon.get()); }
		if (m.hasReward && m.rewardIcon) { render.DrawSprite(m.rewardIcon.get()); }
	}

	// ---- 文字 ----
	auto makeStyle = [](float size, const Vector4& color, float alpha) {
		TextStyle style;
		style.size = size;
		style.color = { color.x, color.y, color.z, color.w * alpha };
		style.outlineWidth = UIStyle::kTextOutlineWidth;
		style.outlineColor = { 0.0f, 0.0f, 0.0f, alpha };
		return style;
	};
	// アイコンの横に、縦中央をそろえて書く
	auto drawBeside = [&](const std::string& text, const Vector2& iconCenter, float iconSize, bool onLeft, const TextStyle& style) {
		Vector2 size = render.MeasureString(text, style);
		float x = onLeft
			? iconCenter.x - iconSize * 0.5f - kTextGap - size.x
			: iconCenter.x + iconSize * 0.5f + kTextGap;
		render.DrawString(text, { x, iconCenter.y - size.y * 0.5f }, style);
	};


	for (auto& m : markers_) {
		// 難易度の星(常に表示): アイコンの上。アイコンと一緒に縮む
		if (m.difficulty > kNoDifficulty) {
			std::string stars;
			for (int s = kMinDifficulty; s <= kMaxDifficulty; ++s) {
				stars += (s <= m.difficulty) ? "★" : "☆";
			}
			TextStyle starStyle = makeStyle(kStarFontSize * m.scale, kStarColor, 1.0f);
			Vector2 starSize = render.MeasureString(stars, starStyle);

			// 近距離では「難易度」を前に付ける
			std::string caption = "難易度 ";
			TextStyle captionStyle = makeStyle(kLabelFontSize, kWhite, m.labelAlpha);
			Vector2 captionSize = render.MeasureString(caption, captionStyle);
			float captionWidth = captionSize.x * m.labelAlpha; // 出てくるにつれて星が横にずれる

			float totalWidth = captionWidth + starSize.x;
			float top = m.pos.y - kIconSize * m.scale * 0.5f - kStarGap - starSize.y;
			top = (std::max)(top, 0.0f);
			float left = m.pos.x - totalWidth * 0.5f;

			if (m.labelAlpha > kMinVisibleAlpha) {
				render.DrawString(caption, { left, top + (starSize.y - captionSize.y) * 0.5f }, captionStyle);
			}
			render.DrawString(stars, { left + captionWidth, top }, starStyle);
		}

		// 部屋と報酬の名前(近距離): アイコンの横
		if (m.labelAlpha > kMinVisibleAlpha) {
			TextStyle labelStyle = makeStyle(kLabelFontSize, kWhite, m.labelAlpha);
			drawBeside(m.roomLabel, m.pos, kIconSize * m.scale, m.textOnLeft, labelStyle);
			if (m.hasReward && !m.rewardLabel.empty()) {
				TextStyle rewardStyle = makeStyle(kLabelFontSize, m.rewardIcon->GetColor(), m.labelAlpha);
				drawBeside(m.rewardLabel, m.pos + kRewardOffset * m.scale, kRewardIconSize * m.scale, m.textOnLeft, rewardStyle);
			}
		}
	}
}
