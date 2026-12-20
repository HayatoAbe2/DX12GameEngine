#pragma once
#include "GameCommon.h"
#include "Objects/Weapon/Weapon.h"
#include "Objects/Bullet/BulletManager.h"
#include "Objects/Character/Enemy/EnemyManager/EnemyManager.h"
#include "Objects/Item/Item.h"
#include "Timer/Timer.h"
#include "Objects/Character/Status/BurnStatus.h"

/// <summary>
/// 渡すポインタまとめ
/// </summary>
struct PassiveContext {
	EnemyManager* enemyManager;
	BulletManager* bulletManager;
};

/// <summary>
/// パッシブアイテム
/// </summary>
class Passive : public Item {
public:
	~Passive() = default;

	/// <param name="description">アイテム説明(UTF-8、改行は\n)。空なら説明を表示しない</param>
	Passive(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx);

	Sprite* GetSprite() { return sprite_.get(); }
	// 名前(説明の上に表示)
	void SetName(const std::string& name);
	const std::string& GetName() const { return name_; }
	// 説明があるか
	bool HasDescription() const { return !description_.empty(); }
	// 説明文
	const std::string& GetDescription() const { return description_; }
	// 説明の表示位置(中心)
	void SetDescriptionPosition(const Vector2& center) { descriptionPos_ = center; }
	void Draw();
	void DrawDescription(); // 説明の表示

	// 常時
	virtual void OnUpdate(Weapon* weapon, Weapon* subWeapon) {}
	// 与ダメージ時
	virtual void OnDealDamage(const Vector2& pos) {}
	// 敵撃破時
	virtual void OnEliminate(const Vector2& enemyPos, Character* self) {}
	// 被弾時
	virtual void OnHit(const Vector2& pos, Character* self) {}
	// 回避時
	virtual void OnDodge(Character* self) {}
	// 炎上の補正(攻撃が当たったときに集める)
	virtual void ModifyBurn(BurnModifier& modifier) const {}

private:
	std::unique_ptr<Sprite> sprite_;
	std::string description_; // アイテム説明
	std::string name_; // アイテム名
	Vector2 nameSize_ = {}; // 名前の大きさ(px)
	Vector2 descriptionSize_ = {}; // 説明文の大きさ(px)
	Vector2 descriptionPos_ = {}; // 説明の表示位置(中心)
	std::unique_ptr<Sprite> background_; // 説明の背景
	const Vector2 kSpriteSize = {80.0f, 80.0f};
	const float kDescriptionFontSize = 22.0f;
	const float kNameFontSize = 28.0f;
	const float kNameGap = 4.0f; // 名前と説明の間
	const Vector4 kNameColor = { 0.75f, 0.55f, 1.0f, 1.0f };

	// 名前+説明のかたまりの大きさ
	Vector2 BlockSize() const;
	const Vector2 kBackgroundPadding = { 22.0f, 3.0f }; // 文字の左右・上下の余白
protected:
	PassiveContext passiveCtx_;

	Timer coolDowntimer_;
};

