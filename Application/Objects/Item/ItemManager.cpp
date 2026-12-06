#include "ItemManager.h"
#include "RunRandom/RunRandom.h"
#include "UI/UISettings.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Weapon/WeaponManager/WeaponManager.h"
#include "Objects/Weapon/Weapon.h"
#include "Engine/Scene/BaseScene/BaseScene.h"
#include "Engine/SceneObject/SceneObject.h"
#include "Objects/Item/World/WorldWeapon/WorldWeapon.h"
#include "Objects/Item/World/WorldPassive/WorldPassive.h"
#include "Objects/Item/World/WorldMoney/WorldMoney.h"
#include "Objects/Item/World/WorldHeal/WorldHeal.h"
#include "Objects/Item/Passive/PassiveItems.h"
#include "Effect/EffectManager.h"
#include "Engine/App/WindowConfig.h"
#include "UI/Icons/ControlIcons.h"

namespace {
	// 拾う操作のアイコン(画面中央の少し上)
	constexpr Vector2 kInteractIconSize = { 64.0f, 64.0f };
	constexpr float kInteractIconY = 260.0f;	// アイコンの上端の高さ
	constexpr Vector2 kInteractIconPos = { WindowConfig::kCenter.x - kInteractIconSize.x * 0.5f, kInteractIconY };
}

void ItemManager::Initialize(WeaponManager* weaponManager, EnemyManager* enemyManager, BulletManager* bulletManager) {
	weaponManager_ = weaponManager;
	enemyManager_ = enemyManager;
	bulletManager_ = bulletManager;

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	// 操作
	controlKey_ = asset.LoadSprite(ControlIcons::kKeyboardTexture);
	controlKey_->SetSize(kInteractIconSize);
	controlKey_->SetPosition(kInteractIconPos);
	ControlIcons::SetCell(controlKey_.get(), ControlIcons::kKeyFPressed);
	controlPad_ = asset.LoadSprite(ControlIcons::kPadTexture);
	controlPad_->SetSize(kInteractIconSize);
	controlPad_->SetPosition(kInteractIconPos);
	ControlIcons::SetCell(controlPad_.get(), ControlIcons::kPadA);
}

void ItemManager::Update(Player* player, RoomState roomState) {
	// 配置予約があれば出現
	for (const auto& request : weaponSpawnRequests_) {
		Drop(request.pos, weaponManager_->GetWeaponByName(request.name));
	}
	weaponSpawnRequests_.clear();

	// 削除(拾われたアイテムはきらめかせる)
	items_.erase(
		std::remove_if(items_.begin(), items_.end(),
			[this](const std::unique_ptr<WorldItem>& item) {
				if (!item->IsDead()) { return false; }
				if (effectManager_) {
					Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
					if (dynamic_cast<WorldMoney*>(item.get())) {
						color = EffectManager::kMoneyColor;
					} else if (dynamic_cast<WorldHeal*>(item.get())) {
						color = EffectManager::kHealColor;
					}
					Vector2 pos = item->GetPosition();
					effectManager_->SpawnPickupEffect({ pos.x, 0.0f, pos.y }, color);
				}
				return true;
			}
		),
		items_.end()
	);
	chests_.erase(
		std::remove_if(chests_.begin(), chests_.end(),
			[](const std::unique_ptr<Chest>& chest) {
				return chest->IsDead();
			}
		),
		chests_.end()
	);

	// 更新
	for (auto& i : items_) {
		i->Update();
		// 自動取得アイテムの移動
		// (お金は戦闘中でも、出現の演出が終わったら吸い寄せる)
		if (i->CanAutoGet() && (roomState == RoomState::Cleared || i->CanAttractAnytime())) {
			i->MoveToPlayer(ToXZ(player->GetTransform().translate));
		}
	}
	for (auto& c : chests_) {
		c->Update();

		if (c->CheckDrop()) {
			// アイテム出現
			ChestItemDrop(c.get());
			isRewardFinished_ = true;
		}
	}

	// 敵全滅時にチェスト出現(アイテムが出るまで部屋はクリアにならない)
	if (roomState == RoomState::Rewarding && prevRoomState_ != RoomState::Rewarding) {
		std::unique_ptr<Chest> chest = std::make_unique<Chest>(ToXZ(player->GetTransform().translate));
		chests_.push_back(std::move(chest));
		isRewardFinished_ = false;
		rewardElapsed_ = 0.0f;
	}
	if (roomState == RoomState::Rewarding && !isRewardFinished_) {
		// 演出が止まってしまっても進めなくならないように
		rewardElapsed_ += GameContext::GetInstance().GetDeltatime();
		if (rewardElapsed_ >= kRewardTimeout) {
			isRewardFinished_ = true;
		}
	}
	prevRoomState_ = roomState;

	// 最短距離にあるアイテムを探す
	interactive_ = nullptr;
	float closestDistance = FLT_MAX;
	for (auto& item : items_) {
		float distance = Length(item->GetPosition() - ToXZ(player->GetTransform().translate));
		if (distance < kInteractRange) {
			if (item->CanInteract() && distance < closestDistance) {
				// インタラクト可能アイテムをセット
				closestDistance = distance;
				interactive_ = item.get();

			} else if (item->CanAutoGet()) {
				// 自動取得する
				item->OnPickup(player);
			}
		}
	}
}

void ItemManager::Draw() {
	for (const auto& i : items_) {
		i->Draw();
	}
	for (const auto& c : chests_) {
		c->Draw();
	}
}

void ItemManager::DrawTransparent() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();
	auto& render = ctx.Render();

	for (const auto& i : items_) {
		i->DrawTransparent();
	}

	// インタラクト可能状態の表示(UIを消しているときは出さない)
	if (interactive_ && UISettings::ShowUI()) {
		// アイテム説明
		if (WorldPassive* passive = dynamic_cast<WorldPassive*>(interactive_)) {
			passive->DrawDescription();
		}

		// 操作表示
		if (!ctx.Scene().GetCurrentScene()->IsEditMode()) {
			if (input.gamepad.IsConnected()) {
				const bool pressed = input.gamepad.IsPress(XINPUT_GAMEPAD_A);
				ControlIcons::SetCell(controlPad_.get(), pressed ? ControlIcons::kPadAPressed : ControlIcons::kPadA);
				render.DrawSprite(controlPad_.get());
			} else {
				const bool pressed = input.keyboard.IsPress(DIK_F);
				ControlIcons::SetCell(controlKey_.get(), pressed ? ControlIcons::kKeyFPressed : ControlIcons::kKeyF);
				render.DrawSprite(controlKey_.get());
			}
		}
	}
}

void ItemManager::DrawOutline() {
	// アウトライン描画
	for (const auto& c : chests_) {
		c->Draw();
	}
}

void ItemManager::Interact(Player* player) {
	// アイテム毎の取得処理
	if(interactive_) interactive_->OnPickup(player);
}

void ItemManager::SpawnWeapon(Vector3 pos, int index, Rarity rarity, bool isForSale) {
	// 設置する
	std::unique_ptr<Weapon> weapon = weaponManager_->GetWeapon(index, rarity);
	std::unique_ptr<WorldItem> newItem = std::make_unique<WorldWeapon>(std::move(weapon), pos, rarity, isForSale);
	items_.push_back(std::move(newItem));
}

void ItemManager::SpawnMoney(Vector3 pos, int amount) {
	pos.y = 0.5f;
	std::unique_ptr<WorldMoney> money = std::make_unique<WorldMoney>(pos, amount);
	items_.push_back(std::move(money));
}

void ItemManager::SpawnHeal(Vector3 pos) {
	pos.y = 0.5f;
	items_.push_back(std::make_unique<WorldHeal>(pos));
}

void ItemManager::SpawnPassive(Vector3 pos, bool isForSale) {
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();
	std::unique_ptr<Passive> p;
	PassiveContext passiveCtx = { enemyManager_, bulletManager_ };

	// 全て出現済みならスキップ
	if (usedPassiveNumbers_.size() >= int(PASSIVEITEM::Count)) return;

	// 未使用の番号が出るまで抽選
	PASSIVEITEM r;
	do {
		r = static_cast<PASSIVEITEM>(RunRandom::Get().Int(RandomStream::Loot, 0, int(PASSIVEITEM::Count) - 1));
	} while (usedPassiveNumbers_.contains(static_cast<int>(r)));
	// 未使用の番号だけを登録
	usedPassiveNumbers_.insert(static_cast<int>(r));

	switch (r) {
	case PASSIVEITEM::Counter:
		p = std::make_unique<Counter>(
			asset.LoadSprite("Resources/Images/Items/16.png"),
			"被弾時に反撃弾を発射",
			passiveCtx);
		break;
	case PASSIVEITEM::Lightning:
		p = std::make_unique<Lightning>(
			asset.LoadSprite("Resources/Images/Items/13.png"),
			"敵に攻撃すると\n近くの敵にも小ダメージ",
			passiveCtx);
		break;
	case PASSIVEITEM::Reload:
		p = std::make_unique<ReloadBoost>(
			asset.LoadSprite("Resources/Images/Items/21.png"),
			"装備していない武器のリロード加速",
			passiveCtx);
		break;
	case PASSIVEITEM::Heal:
		p = std::make_unique<Heal>(
			asset.LoadSprite("Resources/Images/Items/14.png"),
			"敵を倒すたびに小回復",
			passiveCtx);
		break;
	default:
		p = std::make_unique<ExtraAttack>(
			asset.LoadSprite("Resources/Images/Items/6.png"),
			"倒した敵から追撃弾を発射",
			passiveCtx);
		break;
	}
	// 名前
	switch (r) {
	case PASSIVEITEM::Counter:   p->SetName("反撃の護符"); break;
	case PASSIVEITEM::Lightning: p->SetName("雷の指輪"); break;
	case PASSIVEITEM::Reload:    p->SetName("早込めの弾帯"); break;
	case PASSIVEITEM::Heal:      p->SetName("命の雫"); break;
	default:                     p->SetName("追撃の紋章"); break;
	}

	auto newItem = std::make_unique<WorldPassive>(std::move(p), pos, Rarity::Rare, isForSale);
	items_.push_back(std::move(newItem));

	// 拾った場合に出せなくする
	pickedPassiveNumbers_ = usedPassiveNumbers_;
}

void ItemManager::Drop(Vector3 pos, std::unique_ptr<Weapon> weapon) {
	// 武器を落とす
	if (weapon) {
		pos.y = 0.5f;
		auto newItem = std::make_unique<WorldWeapon>(std::move(weapon), pos, weapon->GetData().rarity);
		items_.push_back(std::move(newItem));
	}
}

void ItemManager::SetSpawn(Vector3 pos, const std::string& weaponName) {
	weaponSpawnRequests_.push_back({ pos, weaponName });
}

void ItemManager::Reset() {
	items_.clear();
	weaponSpawned_.clear();
	weaponSaleSpawned_.clear();
	passiveSpawned_.clear();
	passiveSaleSpawned_.clear();

	// 出現して取得していないパッシブを再出現可能に
	usedPassiveNumbers_ = pickedPassiveNumbers_;
}

void ItemManager::Load() {
	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();
	Reset();

	std::vector<InstancedModel*> models;
	for (auto& obj : scene.GetCurrentScene()->GetObjects()) {
		if (dynamic_cast<InstancedModel*>(obj)) {
			auto* model = dynamic_cast<InstancedModel*>(obj);

			if (model->tag == "weaponSpawn") {
				int size = int(model->GetTransforms().size());
				for (int i = 0; i < size; ++i) {
					Transform t = model->GetTransforms()[i];
					if (t.scale == Vector3{ 0,0,0 } || t.translate == Vector3{ 0,0,0 }) continue;
					if (int(weaponSpawned_.size()) < i + 1) weaponSpawned_.resize(i + 1);

					Vector3 pos = Vector3{ t.translate.x, 0.5f, t.translate.z };
					if (!weaponSpawned_[i]) {
						SpawnWeapon(pos, -1, Rarity::Common, false);
						weaponSpawned_[i] = true;
					}
				}
			}

			if (model->tag == "weaponForSale") {
				int size = int(model->GetTransforms().size());

				for (int i = 0; i < size; ++i) {
					Transform t = model->GetTransforms()[i];
					if (t.scale == Vector3{ 0,0,0 } || t.translate == Vector3{ 0,0,0 }) continue;
					if (int(weaponSaleSpawned_.size()) < i + 1) weaponSaleSpawned_.resize(i + 1);
					Vector3 pos = Vector3{ t.translate.x, 0.5f, t.translate.z };
					if (!weaponSaleSpawned_[i]) {
						SpawnWeapon(pos, -1, Rarity::Common, true);
						weaponSaleSpawned_[i] = true;
					}
				}
			}

			if (model->tag == "passive") {
				int size = int(model->GetTransforms().size());

				for (int i = 0; i < size; ++i) {
					Transform t = model->GetTransforms()[i];
					if (t.scale == Vector3{ 0,0,0 } || t.translate == Vector3{ 0,0,0 }) continue;
					if (int(passiveSpawned_.size()) < i + 1) passiveSpawned_.resize(i + 1);
					Vector3 pos = Vector3{ t.translate.x, 0.5f, t.translate.z };
					if (!passiveSpawned_[i]) {
						SpawnPassive(pos, false);
						passiveSpawned_[i] = true;
					}
				}
			}

			if (model->tag == "passiveForSale") {
				int size = int(model->GetTransforms().size());

				for (int i = 0; i < size; ++i) {
					Transform t = model->GetTransforms()[i];
					if (t.scale == Vector3{ 0,0,0 } || t.translate == Vector3{ 0,0,0 }) continue;
					if (int(passiveSaleSpawned_.size()) < i + 1) passiveSaleSpawned_.resize(i + 1);
					Vector3 pos = Vector3{ t.translate.x, 0.5f, t.translate.z };
					if (!passiveSaleSpawned_[i]) {
						SpawnPassive(pos, true);
						passiveSaleSpawned_[i] = true;
					}
				}
			}
		}
	}
}

void ItemManager::ChestItemDrop(Chest* chest) {
	Vector3 pos = { chest->GetPosition().x, 0, chest->GetPosition().y };

	switch (reward_.type) {
	case RewardType::Money:
		SpawnMoney(pos, reward_.amount);
		break;
	case RewardType::Weapon:
		SpawnWeapon(pos, -1, reward_.rarity, false);
		break;
	case RewardType::Passive:
		SpawnPassive(pos, false);
		break;
	case RewardType::Heal:
		SpawnHeal(pos);
		break;
	default:
	{
		// 予定がない部屋(エディタなど)は従来どおり
		switch (RunRandom::Get().Int(RandomStream::Loot, 0, 2)) {
		case 0: SpawnMoney(pos, 30); break;
		case 1: SpawnPassive(pos, false); break;
		case 2: SpawnWeapon(pos, -1, Rarity::Common, false); break;
		}
	}
	break;
	}
}