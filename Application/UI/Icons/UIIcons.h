#pragma once
#include "GameCommon.h"
#include "Map/Room/RoomData.h"
#include "Rarity.h"
#include <string>

/// <summary>
/// UIで使うアイコン(部屋・武器)とレア度の色
/// ポーズメニュー・リザルトで共通に使う
/// </summary>
namespace UIIcons {

	// 部屋タイプのアイコン画像
	inline std::string RoomIconPath(RoomType type) {
		const char* name = "dice_question";
		switch (type) {
		case RoomType::Combat:
		case RoomType::Elite: name = "sword"; break;
		case RoomType::Boss:  name = "skull"; break;
		case RoomType::Shop:  name = "pouch"; break;
		case RoomType::Goal:  name = "flag_triangle"; break;
		default: break;
		}
		return std::string("Resources/Images/UI/Icons/") + name + ".png";
	}

	// 部屋タイプのアイコンの色
	inline Vector4 RoomIconColor(RoomType type) {
		switch (type) {
		case RoomType::Elite: return { 1.0f, 0.3f, 0.3f, 1.0f };
		case RoomType::Boss:  return { 0.6f, 0.3f, 1.0f, 1.0f };
		default:              return { 1.0f, 1.0f, 1.0f, 1.0f };
		}
	}

	// 武器のアイコン画像(モデル名から。なければ空)
	inline std::string WeaponIconPath(const std::string& modelName) {
		if (modelName == "AssaultRifle.obj") { return "Resources/Images/Control/equipmentAssaultRifle.png"; }
		if (modelName == "Pistol.obj")       { return "Resources/Images/Control/equipmentPistol.png"; }
		if (modelName == "Shotgun.obj")      { return "Resources/Images/Control/equipmentShotgun.png"; }
		if (modelName == "Spellbook.obj")    { return "Resources/Images/Control/equipmentSpellbook.png"; }
		if (modelName == "Wavegun.obj")      { return "Resources/Images/Control/equipmentWavegun.png"; }
		return "";
	}

	// レア度の色(明るい背景でも暗い背景でも読める色)
	inline Vector4 RarityColor(Rarity rarity) {
		switch (rarity) {
		case Rarity::Rare:      return { 0.4f, 0.6f, 1.0f, 1.0f };
		case Rarity::Epic:      return { 0.8f, 0.45f, 1.0f, 1.0f };
		case Rarity::Legendary: return { 1.0f, 0.8f, 0.2f, 1.0f };
		default:                return { 0.85f, 0.85f, 0.85f, 1.0f };
		}
	}
}
