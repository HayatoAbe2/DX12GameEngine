#pragma once
#include "GameCommon.h"
#include "Objects/Item/World/WorldItem.h"
#include "Objects/Item/World/Chest/Chest.h"
#include "Rarity.h"
#include "Map/Room/RoomData.h"
#include <optional>
#include <unordered_set>

class Player;
class WeaponManager;
class EnemyManager;
class BulletManager;
class EffectManager;
struct PassiveData;
class Camera;

/// <summary>
/// ドロップしたアイテムの管理
/// </summary>
class ItemManager {
public:
	void Initialize(WeaponManager* weaponManager, EnemyManager* enemyManager, BulletManager* bulletManager);
	// 拾ったときのエフェクトを出す先
	void SetEffectManager(EffectManager* effectManager) { effectManager_ = effectManager; }
	void Update(Player* player, RoomState roomState);
	// 描画(不透明なモデル: アイテム・宝箱)
	void Draw();
	// マップ上に置く透明なものの描画(光の柱・アイコンの板ポリ)。不透明なものをすべて描いた後、弾より先に呼ぶ
	void DrawBillboards();
	// 画面に貼るものの描画(値段・説明・操作表示)。弾より後に呼ぶ
	void DrawTransparent();
	void DrawOutline();

	// 近くのアイテムにインタラクト
	void Interact(Player* player);

	// 新しく出現させる
	// 武器: index が -1 ならランダム。rarity を指定するとそのレア度の武器から選ぶ(std::nullopt ならすべての武器から)
	void SpawnWeapon(Vector3 pos, int index, std::optional<Rarity> rarity, bool isForSale);
	void SpawnMoney(Vector3 pos,int amount);
	// 回復アイテム(部屋の報酬だけで使う)
	void SpawnHeal(Vector3 pos);
	void SpawnPassive(Vector3 pos, bool isForSale);

	// 持っていたものを落とす
	void Drop(Vector3 pos,std::unique_ptr<Weapon> weapon);

	// 配置リセット
	void Reset();

	// 次フレームに武器を配置(描画段階での生成をしないため)。名前は WeaponManager::GetWeaponNames() のもの
	void SetSpawn(Vector3 pos, const std::string& weaponName);
	// 次フレームにパッシブを配置(エディタから試す用。抽選には影響しない)。key は PassiveData::key
	void SetPassiveSpawn(Vector3 pos, const std::string& key);
	// 落ちているパッシブを、読み直したデータにする(エディタで保存したとき)
	void RefreshPassives();

	// シーンを見て配置
	void Load();

	// インタラクト中のアイテム
	WorldItem* GetInteractive() { return interactive_; }

	// 報酬セット
	void SetReward(const RewardPlan& reward) { reward_ = reward; }

	// 敵全滅後の宝箱からアイテムが出たか
	bool IsRewardFinished() const { return isRewardFinished_; }
	
private:
	// 宝箱からの出現
	void ChestItemDrop(Chest* chest);
	// 抽選で出せるパッシブか
	bool CanSpawnPassive(const PassiveData& data) const;

	// 部屋状態
	RoomState prevRoomState_ = RoomState::Entered;

	// 宝箱の報酬
	bool isRewardFinished_ = false;
	float rewardElapsed_ = 0.0f;
	const float kRewardTimeout = 5.0f; // 宝箱の演出が終わらなくても、この時間でクリアにする(保険)

	std::unique_ptr<Sprite> controlKey_ = nullptr;
	std::unique_ptr<Sprite> controlPad_ = nullptr;
	WeaponManager* weaponManager_ = nullptr;
	EnemyManager* enemyManager_ = nullptr;
	BulletManager* bulletManager_ = nullptr;
	EffectManager* effectManager_ = nullptr;

	// 落ちているアイテム
	std::vector<std::unique_ptr<WorldItem>> items_;
	std::vector<std::unique_ptr<Chest>> chests_;

	// インタラクト対称
	WorldItem* interactive_ = nullptr;
	const float kInteractRange = 2.0f; // インタラクト範囲

	std::vector<bool> weaponSpawned_;
	std::vector<bool> weaponSaleSpawned_;
	std::vector<bool> passiveSpawned_;
	std::vector<bool> passiveSaleSpawned_;

	// 次フレームに配置する武器の予約(同じフレームに複数押されても全部出す)
	struct WeaponSpawnRequest {
		Vector3 pos;
		std::string name;
	};
	std::vector<WeaponSpawnRequest> weaponSpawnRequests_;

	// 次フレームに配置するパッシブの予約
	struct PassiveSpawnRequest {
		Vector3 pos;
		std::string key;
	};
	std::vector<PassiveSpawnRequest> passiveSpawnRequests_;

	// 出現したパッシブの識別名(同じものを2回出さない)
	std::unordered_set<std::string> usedPassives_;
	std::unordered_set<std::string> pickedPassives_;

	// 報酬
	RewardPlan reward_;
};
 
