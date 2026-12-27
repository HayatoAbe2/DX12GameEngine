#include "EnemyManager.h"
#include "RunRandom/RunRandom.h"
#include "RunLogger/RunLogger.h"
#include <cmath>
#include "GameCommon.h"
#include "Objects/Character/Enemy/EnemyStatus.h"
#include "Objects/Attack/AttackCatalog.h"
#include "Objects/Bullet/BulletManager.h"
#include "Map/MapCheck.h"
#include "Map/MapTile.h"
#include "Engine/Scene/BaseScene/BaseScene.h"
#include "Engine/SceneObject/SceneObject.h"
#include "Objects/Item/ItemManager.h"
#include "Data/EnemySerializer.h"
#include "Effect/EffectManager.h"
#include "RunStats/RunStats.h"

#include <algorithm>
#include <fstream>
#include <limits>
#include <cassert>
#include <numbers>
#include <Externals/nlohmann/json.hpp>

std::vector<std::string> EnemyManager::GetEnemyNames() const {
	std::vector<std::string> names;
	names.reserve(enemyDataMap_.size());
	for (const auto& [name, data] : enemyDataMap_) {
		names.push_back(name);
	}

	std::sort(names.begin(), names.end());
	return names;
}

void EnemyManager::Update(MapCheck* mapCheck, Player* player, BulletManager* bulletManager, ItemManager* itemManager) {
	// すぐ出現させる予約(デバッグ用)
	for (const auto& request : spawnRequests_) {
		std::vector<std::unique_ptr<Enemy>> enemies = MakeEnemies(request.pos, request.name);
		for (auto& enemy : enemies) {
			enemy->SetRank(GetRoomEnemyRank());
			enemy->SetPractice(request.isPractice);
			enemy->SetHpRate(request.hpRate);
		}
		Spawn(std::move(enemies));
	}
	spawnRequests_.clear();

	// 召喚された敵(強さは部屋の難易度に合わせる。お金は落とさず、格は部屋の種類に関係なく通常)
	for (const auto& request : summonRequests_) {
		const DifficultyLevel& difficulty = floorManager_->GetConfig().DifficultyOf(floorManager_->GetCurrentPlan().difficulty);
		std::vector<std::unique_ptr<Enemy>> enemies = MakeEnemies(request.pos, request.name, difficulty, 1);
		for (auto& enemy : enemies) {
			enemy->SetSummonerId(request.summonerId);
			enemy->SetMoneyRate(0.0f);
		}
		Spawn(std::move(enemies));
	}
	summonRequests_.clear();

	mapCheck_ = mapCheck;
	for (const auto& enemy : activeEnemies_) {
		enemy->Update(mapCheck, player, bulletManager);
	}

	activeEnemies_.erase(
		std::remove_if(activeEnemies_.begin(), activeEnemies_.end(),
			[&](const std::unique_ptr<Enemy>& enemy) {
				if (enemy->IsRemovable()) {
					// 練習用は、消すだけ(倒した数・お金・武器なし。武器の抽選もしないので、後の抽選はずれない)
					if (enemy->IsPractice()) {
						if (effectManager_ && !enemy->HasFallen()) {
							effectManager_->SpawnDeathEffect(enemy->GetTransform().translate, enemy->GetRadius());
						}
						return true;
					}

					RunStats::Get().kills++;
					RunLogger::Get().Kill(enemy->GetLogName(), enemy->HasFallen());

					// 撃破エフェクト(穴に落ちた敵には出さない)
					if (effectManager_ && !enemy->HasFallen()) {
						effectManager_->SpawnDeathEffect(enemy->GetTransform().translate, enemy->GetRadius());
					}

					// お金(難易度で額が変わる)
					int money = int(std::lround(float(kDropMoney) * enemy->GetMoneyRate()));
					if (money > 0) {
						itemManager->SpawnMoney(enemy->GetTransform().translate, money);
					}

					// 召喚された敵は、武器も落とさない(抽選もしない)
					if (enemy->IsSummoned()) { return true; }

					// 武器ドロップ(穴に落ちた敵からは出さない)
					// 抽選は落ちたかどうかに関係なく行う(シードで再現したとき、後の抽選がずれないように)
					bool dropWeapon = RunRandom::Get().Int(RandomStream::Loot, 0, kWeaponDropRollMax) >= kWeaponDropThreshold;
					if (dropWeapon && !enemy->HasFallen()) {
						itemManager->SpawnWeapon(enemy->GetTransform().translate, -1, std::nullopt, false);
					}

					return true;
				}
				return false;
			}
		),
		activeEnemies_.end()
	);
}


void EnemyManager::Draw() {
	for (const auto& enemy : activeEnemies_) {
		enemy->Draw();
	}
}

void EnemyManager::DrawTransparent() {
	for (const auto& enemy : activeEnemies_) {
		enemy->DrawTransparent();
	}
}

void EnemyManager::DrawOutline() {
	for (const auto& enemy : activeEnemies_) {
		enemy->DrawOutline();
	}
}

void EnemyManager::DrawStatusUI() {
	for (const auto& enemy : activeEnemies_) {
		enemy->DrawStatusUI();
	}
}

void EnemyManager::Spawn(std::vector<std::unique_ptr<Enemy>> enemy) {
	// 控えの敵を出現させる
	for (auto& e : enemy) {
		// 出現エフェクト
		if (effectManager_) {
			effectManager_->SpawnAppearEffect(e->GetTransform().translate, e->GetRadius(), e->GetAppearTime());
		}
		activeEnemies_.push_back(std::move(e));
	}
}

void EnemyManager::RequestSpawn(Vector3 pos, const std::string& name, bool isPractice, float hpRate) {
	spawnRequests_.push_back({ pos, name, isPractice, hpRate });
}

bool EnemyManager::Summon(const Enemy& summoner, const SummonShape& shape) {
	// 召喚された敵が、さらに召喚して増え続けないようにする
	if (summoner.IsSummoned() || !mapCheck_) { return false; }
	const auto data = enemyDataMap_.find(shape.enemyName);
	if (data == enemyDataMap_.end()) { return false; }

	// 残りの数(生きている敵と、これから出る敵を数える)
	const auto isMine = [&](const auto& enemy) { return enemy->GetSummonerId() == summoner.GetId() && !enemy->IsDead(); };
	const auto isReserved = [&](const SummonRequest& request) { return request.summonerId == summoner.GetId(); };
	const int aliveCount = int(std::count_if(activeEnemies_.begin(), activeEnemies_.end(), isMine)
		+ std::count_if(summonRequests_.begin(), summonRequests_.end(), isReserved));
	const int count = (std::min)(shape.enemyCount, shape.maxAlive - aliveCount);

	// 自分のまわりに等間隔で出す
	constexpr float kFullAngle = 2.0f * std::numbers::pi_v<float>;
	const Vector2 center = ToXZ(summoner.GetTransform().translate);
	const float startAngle = RunRandom::Get().Float(RandomStream::AI, 0.0f, kFullAngle);
	bool summoned = false;
	for (int i = 0; i < count; ++i) {
		Vector2 pos{};
		if (!FindSummonPosition(center, startAngle + kFullAngle * float(i) / float(count), shape.distance, data->second.status, pos)) { continue; }
		summonRequests_.push_back({ { pos.x, 0.0f, pos.y }, shape.enemyName, summoner.GetId() });
		summoned = true;
	}
	return summoned;
}

bool EnemyManager::FindSummonPosition(const Vector2& center, float angle, float distance, const EnemyStatus& status, Vector2& outPos) const {
	constexpr float kStep = 2.0f * std::numbers::pi_v<float> / float(kSummonDirectionCount);
	for (float rate : kSummonDistanceRates) {
		for (int i = 0; i < kSummonDirectionCount; ++i) {
			const float direction = angle + kStep * float(i);
			const Vector2 pos = center + Vector2{ std::cos(direction), std::sin(direction) } * (distance * rate);
			// 途中の壁は越えない。穴は、飛べない敵が落ちないよう着く位置だけ調べる
			if (!mapCheck_->CanWalkStraight(center, pos, status.radius, true)) { continue; }
			if (!status.canFly && !mapCheck_->CanWalkStraight(pos, pos, status.radius, false)) { continue; }
			outPos = pos;
			return true;
		}
	}
	return false;
}

void EnemyManager::CreateEnemy(Vector3 pos, const std::string& name, const DifficultyLevel& difficulty) {
	std::vector<std::unique_ptr<Enemy>> enemies = MakeEnemies(pos, name, difficulty);

	// 部屋の種類で格を決める(状態異常の発動に必要な量が変わる)
	const EnemyRank rank = GetRoomEnemyRank();
	for (auto& enemy : enemies) {
		enemy->SetRank(rank);
	}

	inactiveEnemies_.push_back(std::move(enemies));
}

EnemyRank EnemyManager::GetRoomEnemyRank() const {
	if (!floorManager_) { return EnemyRank::Normal; }
	switch (floorManager_->GetCurrentType()) {
	case RoomType::Elite: return EnemyRank::Elite;
	case RoomType::Boss:  return EnemyRank::Boss;
	default:              return EnemyRank::Normal;
	}
}

EnemyAnimator::Animations EnemyManager::LoadAnimations(const EnemyData& data) {
	EnemyAnimator::Animations animations{};
	const bool useAnimation = std::any_of(data.animations.begin(), data.animations.end(),
		[](const CharacterAnimation& a) { return a.index >= 0; });
	if (useAnimation) {
		const std::vector<std::shared_ptr<Animation>> loaded = GameContext::GetInstance().Asset().LoadAnimation("Resources/Models/Enemy", data.modelName);
		for (int j = 0; j < static_cast<int>(EnemyAnimations::Count); ++j) {
			const CharacterAnimation& setting = data.animations[j];
			if (setting.index < 0 || setting.index >= static_cast<int>(loaded.size())) { continue; }

			auto animation = std::make_shared<Animation>(*loaded[setting.index]);
			animation->isLoop = (j == static_cast<int>(EnemyAnimations::Idle)); // 通常だけループ
			animation->SetTotalDuration(setting.duration);
			animations[j] = std::move(animation);
		}
	}
	return animations;
}

std::unique_ptr<Model> EnemyManager::CreateDisplayModel(const std::string& name) const {
	const auto it = enemyDataMap_.find(name);
	if (it == enemyDataMap_.end()) { return nullptr; }

	auto model = GameContext::GetInstance().Asset().LoadModel("Resources/Models/Enemy", it->second.modelName);
	if (!model) { return nullptr; }
	const EnemyAnimator::Animations animations = LoadAnimations(it->second);
	if (const auto& idle = animations[static_cast<int>(EnemyAnimations::Idle)]) { model->SetAnimation(idle); }
	return model;
}

std::vector<std::unique_ptr<Enemy>> EnemyManager::MakeEnemies(Vector3 pos, const std::string& name, const DifficultyLevel& difficulty, int count) {
	std::vector<std::unique_ptr<Enemy>> enemies;

	auto it = enemyDataMap_.find(name);
	if (it == enemyDataMap_.end()) { // 見つからない
		return enemies;
	}
	const EnemyData& data = it->second;

	// 難易度でHP・接触ダメージを変える(元のデータは変えない)
	EnemyStatus status = data.status;
	status.hp *= difficulty.hpRate;
	if (status.traits.contactDamage) { status.traits.contactDamage->damage *= difficulty.damageRate; }

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	const EnemyAnimator::Animations enemyAnimations = LoadAnimations(data);

	int n = count > 0 ? count : RunRandom::Get().Int(RandomStream::Spawn, data.minSpawnCount, data.maxSpawnCount);
	for (int i = 0; i < n; ++i) {
		auto model = asset.LoadModel("Resources/Models/Enemy", data.modelName);
		auto shadow = asset.LoadModel("Resources/Models/Enemy", data.modelName);
		model->SetLightingGroup(LightingGroup::Character); // 暗い中でも見えるように

		// 通常アニメーション
		if (const auto& idle = enemyAnimations[static_cast<int>(EnemyAnimations::Idle)]) {
			model->SetAnimation(idle);
			shadow->SetAnimation(idle);
		}

		// 位置をずらす
		Vector3 spawnPos = pos;
		if (i > 0) {
			spawnPos = pos + Vector3{ RunRandom::Get().Float(RandomStream::Spawn, -1,1), 0, RunRandom::Get().Float(RandomStream::Spawn, -1,1) };
			model->SetTranslate(spawnPos);
			shadow->SetTranslate(spawnPos);
		}

		enemies.push_back(std::make_unique<Enemy>(std::move(model), std::move(shadow), spawnPos, status, enemyAnimations,
			data.animations[static_cast<int>(EnemyAnimations::Attack)].fireTime));
		// 攻撃割り当て
		enemies.back()->SetAttackPhases(data.attackPhases, difficulty.damageRate);
		enemies.back()->SetLogName(name);
		enemies.back()->SetDisplayName(data.displayName.empty() ? name : data.displayName, data.title);
		enemies.back()->SetMoneyRate(difficulty.moneyRate);
		// 召喚
		enemies.back()->SetId(nextEnemyId_++);
		enemies.back()->SetSummonFunc([this](const Enemy& summoner, const SummonShape& shape) { return Summon(summoner, shape); });
	}

	return enemies;
}

void EnemyManager::Reset() {
	spawnRequests_.clear();
	summonRequests_.clear();
	activeEnemies_.clear();
	isSpawned_.clear();
}

void EnemyManager::AddExtraSpawnPositions(std::vector<Vector2>& positions, int count, const MapTile& mapTile) const {
	if (int(positions.size()) >= count) { return; }

	const auto& map = mapTile.GetMap();
	const int height = int(map.size());
	const int width = height > 0 ? int(map[0].size()) : 0;
	const float tileSize = mapTile.GetTileSize();
	const Vector2 startPos = floorManager_->GetStartPos();

	// 候補: 出現範囲の中で、周り8マスも床で、部屋の入り口から離れた床
	std::vector<Vector2> candidates;
	for (int y = 1; y < height - 1; ++y) {
		for (int x = 1; x < width - 1; ++x) {
			bool isOpen = true;
			for (int dy = -1; dy <= 1 && isOpen; ++dy) {
				for (int dx = -1; dx <= 1; ++dx) {
					if (map[y + dy][x + dx] != Tile::Floor) { isOpen = false; break; }
				}
			}
			if (!isOpen) { continue; }

			const Vector2 pos = { float(x - width / 2) * tileSize, float(y - height / 2) * tileSize };
			for (const AABB2D& area : spawnArea_) {
				if (!CheckCollision(area, pos)) { continue; }
				// プレイヤーが出現範囲に入る位置
				const Vector2 entrance = {
					std::clamp(startPos.x, area.min.x, area.max.x),
					std::clamp(startPos.y, area.min.y, area.max.y) };
				if (Length(pos - entrance) >= kExtraSpawnEntranceDistance) { candidates.push_back(pos); }
				break;
			}
		}
	}

	while (int(positions.size()) < count && !candidates.empty()) {
		// 他の出現地点から離れている候補。なければ、その中でいちばん離れているもの
		std::vector<Vector2> spaced;
		Vector2 farthest = candidates[0];
		float farthestDistance = -1.0f;
		for (const Vector2& candidate : candidates) {
			float nearest = (std::numeric_limits<float>::max)();
			for (const Vector2& pos : positions) { nearest = (std::min)(nearest, Length(candidate - pos)); }
			if (nearest >= kExtraSpawnInterval) { spaced.push_back(candidate); }
			if (nearest > farthestDistance) {
				farthestDistance = nearest;
				farthest = candidate;
			}
		}
		if (farthestDistance <= 0.0f) { return; } // 全ての候補が埋まっている

		positions.push_back(spaced.empty() ? farthest
			: spaced[RunRandom::Get().Int(RandomStream::Spawn, 0, int(spaced.size()) - 1)]);
	}
}

void EnemyManager::Load(RandomSettings* random, const MapTile& mapTile) {
	LoadEnemyData();

	isSpawned_.clear();
	spawnArea_.clear();
	spawnPos_.clear();
	summonRequests_.clear();
	activeEnemies_.clear();
	inactiveEnemies_.clear();

	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();

	// モデル座標をスポーン位置に反映
	std::vector<InstancedModel*> models;
	for (auto& obj : scene.GetCurrentScene()->GetObjects()) {
		if (dynamic_cast<InstancedModel*>(obj)) {
			auto* model = dynamic_cast<InstancedModel*>(obj);
			models.push_back(model);
		}
	}

	std::vector<Vector2> positions; // 全ての出現位置
	for (auto& model : models) {
		if (model->tag == "enemySpawn") {
			for (auto& t : model->GetTransforms()) {
				if (t.scale.x != 0 ||
					t.scale.y != 0 ||
					t.scale.z != 0) {
					AABB2D aabb = { {t.translate.x - t.scale.x / 2.0f, t.translate.z - t.scale.z / 2.0f }, {t.translate.x + t.scale.x / 2.0f, t.translate.z + t.scale.z / 2.0f} };
					spawnArea_.push_back(aabb);
				}
			}
		} else if (model->tag == "enemySpawnPoint") {
			for (auto& t : model->GetTransforms()) {
				if (t.scale == Vector3{ 0,0,0 }) {
					continue;
				}

				// 出現座標追加
				positions.push_back(ToXZ(t.translate));
			}
		}
	}

	const RoomPlan& plan = floorManager_->GetCurrentPlan();
	// 出現数
	int spawnCount = 0;
	if (plan.planned) {
		spawnCount = int(plan.enemies.size());
	} else {
		// 予定がない部屋: 深くなるほど増やす
		spawnCount = kDefaultSpawnCount;
		for (int depth : kSpawnIncreaseDepths) {
			if (floorManager_->GetCurrentDepth() > depth) { spawnCount++; }
		}
		if (floorManager_->GetCurrentType() == RoomType::Boss) { spawnCount = kBossSpawnCount; }
	}
	// 部屋に置いた出現地点より敵が多いときは、足りない分を足す
	AddExtraSpawnPositions(positions, spawnCount, mapTile);
	spawnCount = min(spawnCount, int(positions.size()));

	for (size_t i = 0; i < spawnCount; ++i) {
		// 残っている候補からランダムに1つ選ぶ
		const int index = RunRandom::Get().Int(RandomStream::Spawn, 0, int(positions.size()) - 1);
		const auto spawnPos = positions[index];

		// 重複を防ぐため削除
		positions.erase(positions.begin() + index);

		// 実際に出現させる地点
		spawnPos_.push_back(spawnPos);
		isSpawned_.push_back(false);

		const std::string enemyName = plan.planned ? plan.enemies[i] : random->SelectEnemy(floorManager_->GetCurrentDepth(), floorManager_->GetCurrentType());

		// 部屋の難易度(通常の戦闘部屋以外は等倍)
		CreateEnemy({ spawnPos.x, 0, spawnPos.y }, enemyName, floorManager_->GetConfig().DifficultyOf(plan.difficulty));

	}
}

void EnemyManager::SpawnCheck(const Vector3& playerPos, MapCheck* mapCheck) {

	for (int i = 0; i < spawnArea_.size(); ++i) {
		for (int j = 0; j < isSpawned_.size(); ++j) {
			if (!isSpawned_[j]) {
				// 入ったら出現
				if (CheckCollision(spawnArea_[i], ToXZ(playerPos))) {

					// 範囲内の出現ポイント
					if (CheckCollision(spawnArea_[i], spawnPos_[j])) {
						Spawn(std::move(inactiveEnemies_[j]));
						isSpawned_[j] = true;
					}
				}
			}
		}
	}
}

std::vector<Enemy*> EnemyManager::GetEnemies() {
	std::vector<Enemy*> result;
	result.reserve(activeEnemies_.size());
	for (auto& e : activeEnemies_) {
		result.push_back(e.get());
	}
	return result;
}

const Enemy* EnemyManager::GetBoss() const {
	const Enemy* boss = nullptr;
	for (const auto& enemy : activeEnemies_) {
		if (enemy->GetRank() != EnemyRank::Boss) { continue; }
		if (!enemy->IsDead()) { return enemy.get(); }
		if (!boss) { boss = enemy.get(); }
	}
	return boss;
}

const Enemy* EnemyManager::TakeBossIntro() {
	const Enemy* boss = GetBoss();
	if (!boss || boss->IsDead() || boss->IsAppearing() || boss->IsIntroPlayed()) { return nullptr; }

	// 同時に出たボスがいても、カットインは1回にする
	for (const auto& enemy : activeEnemies_) {
		if (enemy->GetRank() == EnemyRank::Boss) { enemy->SetIntroPlayed(); }
	}
	return boss;
}

void EnemyManager::LoadEnemyData() {
	// 敵が使う攻撃も一緒に読み直す
	AttackCatalog::Reload();

	const std::string path = "Resources/Data/Enemies/Enemies.json";
	std::ifstream file(path);
	if (!file.is_open()) { return; }

	nlohmann::json j;
	try {
		file >> j;
	} catch (...) {
		// 壊れたファイルのときは、今ある敵データを残す
		return;
	}
	if (!j.is_object()) { return; }

	enemyDataMap_.clear();
	for (const auto& [name, data] : j.items()) {
		enemyDataMap_.emplace(name, EnemySerializer::FromJson(data));
	}
}
