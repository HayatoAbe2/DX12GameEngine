#pragma once
#include "GameCommon.h"
#include "Objects/Weapon/Weapon.h"
#include "Objects/Bullet/BulletManager.h"
#include "Objects/Character/Enemy/EnemyManager/EnemyManager.h"
#include "Objects/Item/Item.h"
#include "Objects/Item/Passive/PassiveData.h"
#include "Timer/Timer.h"
#include "Objects/Weapon/AttackModifier.h"
#include <memory>
#include <vector>

class Player;

/// <summary>
/// 渡すポインタまとめ
/// </summary>
struct PassiveContext {
	EnemyManager* enemyManager;
	BulletManager* bulletManager;
};

/// <summary>
/// パッシブアイテム(中身は PassiveData の「いつも働く効果」と「条件 + 効果」)
/// </summary>
class Passive final : public Item {
public:
	Passive(std::shared_ptr<const PassiveData> data, PassiveContext ctx);

	// データを差し替える(エディタで保存したとき、持っているものにも反映する)
	// 画像を読み込むことがあるので、描画の途中では呼ばない
	void SetData(std::shared_ptr<const PassiveData> data);
	const PassiveData& GetData() const { return *data_; }

	Sprite* GetSprite() { return sprite_.get(); }
	// アイコンの画像(マップ上の板ポリに貼る)
	const std::shared_ptr<Texture>& GetIconTexture() const { return iconTexture_; }
	// 名前
	const std::string& GetName() const { return data_->name; }
	// 説明があるか
	bool HasDescription() const { return !description_.empty(); }
	// 説明文(効果の値が入ったもの)
	const std::string& GetDescription() const { return description_; }
	// 説明の表示位置(中心)
	void SetDescriptionPosition(const Vector2& center) { descriptionPos_ = center; }
	void Draw();
	void DrawDescription(); // 説明の表示

	// 毎フレームの更新(控えの武器への効果と、続いている強化の時間)
	void Update(Weapon* weapon, Weapon* subWeapon);
	// 攻撃の補正を書き足す(撃つとき・攻撃が当たったときに集める)
	void ModifyAttack(AttackModifier& modifier) const;

	/// <summary>
	/// 条件が起きたことを知らせる。合う条件の効果が働く
	/// </summary>
	/// <param name="pos">起きた場所(弾や範囲ダメージの中心になる)</param>
	/// <param name="self">持っているプレイヤー</param>
	/// <param name="fromPassive">パッシブが出した弾・爆発などで起きたか</param>
	void OnTrigger(PassiveTrigger trigger, const Vector2& pos, Player* self, bool fromPassive);

private:
	// 効果の処理
	void Apply(const ShootEffect& effect, const Vector2& pos, Player* self);
	void Apply(const HealEffect& effect, const Vector2& pos, Player* self);
	void Apply(const AreaDamageEffect& effect, const Vector2& pos, Player* self);
	void Apply(const BlastEffect& effect, const Vector2& pos, Player* self);
	void Apply(const BuffEffect& effect, const Vector2& pos, Player* self);

	std::shared_ptr<const PassiveData> data_;
	std::vector<Timer> intervalTimers_; // 条件ごとの、次に発動できるまでの時間(data_->rules と同じ並び)

	// 続いている強化
	struct ActiveBuff {
		const BuffEffect* effect;	// data_ の中の効果
		Timer timer;
	};
	std::vector<ActiveBuff> activeBuffs_;

	PassiveContext passiveCtx_;

	std::unique_ptr<Sprite> sprite_;
	std::shared_ptr<Texture> iconTexture_;
	std::string description_; // 値を入れた説明文
	Vector2 nameSize_ = {}; // 名前の大きさ(px)
	Vector2 descriptionSize_ = {}; // 説明文の大きさ(px)
	Vector2 descriptionPos_ = {}; // 説明の表示位置(中心)
	std::unique_ptr<Sprite> background_; // 説明の背景
	const Vector2 kSpriteSize = {80.0f, 80.0f};
	static constexpr float kBuffIconScale = 1.3f; // 強化が続いている間のアイコンの大きさ(倍率)
	const float kDescriptionFontSize = 22.0f;
	const float kNameFontSize = 28.0f;
	const float kNameGap = 4.0f; // 名前と説明の間
	const Vector4 kNameColor = { 0.75f, 0.55f, 1.0f, 1.0f };

	// 名前+説明のかたまりの大きさ
	Vector2 BlockSize() const;
	const Vector2 kBackgroundPadding = { 22.0f, 3.0f }; // 文字の左右・上下の余白
};
