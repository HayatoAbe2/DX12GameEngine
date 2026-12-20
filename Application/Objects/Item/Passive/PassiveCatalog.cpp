#include "PassiveCatalog.h"
#include "Objects/Item/Passive/Counter/Counter.h"
#include "Objects/Item/Passive/Lightning/Lightning.h"
#include "Objects/Item/Passive/Reload/ReloadBoost.h"
#include "Objects/Item/Passive/Heal/Heal.h"
#include "Objects/Item/Passive/ExtraAttack/ExtraAttack.h"
#include "Objects/Item/Passive/Ignite/IgniteGem.h"
#include <array>
#include <cassert>

namespace PassiveCatalog {
	namespace {
		template <class T>
		std::unique_ptr<Passive> Make(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx) {
			return std::make_unique<T>(std::move(sprite), std::move(description), ctx);
		}

		// 並び順は抽選の番号になる(シード固定のランを再現するため、途中に挿入せず末尾に足す)
		constexpr std::array kPassives = {
			Definition{ "反撃の宝石",		"被弾時に反撃弾を発射",						"Resources/Images/Items/16.png", &Make<Counter> },
			Definition{ "雷の宝石",		"敵に攻撃すると\n近くの敵にも小ダメージ",		"Resources/Images/Items/13.png", &Make<Lightning> },
			Definition{ "バックパック",	"装備していない武器のリロード加速",			"Resources/Images/Items/21.png", &Make<ReloadBoost> },
			Definition{ "命の宝石",		"敵を倒すたびに小回復",						"Resources/Images/Items/14.png", &Make<Heal> },
			Definition{ "追撃の宝石",		"倒した敵から追撃弾を発射",					"Resources/Images/Items/6.png",  &Make<ExtraAttack> },
			Definition{ "炎の宝石",		"攻撃が当たると10%で敵を炎上させる\n(強い敵はゲージが溜まる)",	"Resources/Images/Items/FireGem.png", &Make<IgniteGem> },
		};
	}

	std::span<const Definition> All() {
		return kPassives;
	}

	std::unique_ptr<Passive> Create(size_t index, PassiveContext ctx) {
		assert(index < kPassives.size());
		const Definition& def = kPassives[index];

		auto& asset = GameContext::GetInstance().Asset();
		std::unique_ptr<Passive> p = def.create(asset.LoadSprite(def.spritePath), def.description, ctx);
		p->SetName(def.name);
		return p;
	}
}
