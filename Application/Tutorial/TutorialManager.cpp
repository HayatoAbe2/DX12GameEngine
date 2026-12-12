#include "TutorialManager.h"
#include "Map/MapTile.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Character/Enemy/EnemyManager/EnemyManager.h"
#include "Effect/EffectManager.h"
#include "Objects/Item/ItemManager.h"
#include "Objects/Weapon/WeaponManager/WeaponManager.h"

namespace {
	constexpr float kMoveDistance = 4.0f;			// 歩く段階: この距離を歩いたら終わり
	constexpr float kMaxMoveStep = 1.0f;			// 1フレームでこれより動いたら(部屋の移動など)歩いた距離に数えない
	constexpr float kDodgePassDistance = 3.0f;		// 回避の段階: 目印からこの距離だけ出口側(北)へ渡ったら終わり
	constexpr float kGateOpenTime = 0.5f;			// ゲートが縮んで消えるまでの時間
	constexpr float kGateSize = 1.5f;				// ゲート1マスの大きさ(マップのタイルと同じ)
	// 部屋の目印(部屋データの Model のタグ)
	constexpr const char* kFirstWeaponMarkerTag = "tutorial_pickup";	// 1本目の武器を置く
	constexpr const char* kSecondWeaponMarkerTag = "tutorial_change";	// 2本目の武器を置く(持ち替えもここで)
	constexpr const char* kDummyMarkerTag = "enemy_dummy";				// ダミーの敵を出す
	constexpr const char* kDodgeMarkerTag = "tutorial_dodge";			// 回避で越える穴

	// 置くもの(名前は WeaponManager・Enemies.json のもの)
	constexpr const char* kFirstWeaponName = "Pistol";
	constexpr const char* kSecondWeaponName = "Shotgun";
	constexpr const char* kDummyEnemyName = "Dummy";

	// 段階を終えたときの音(ゲートが開くときと、全部終わったときは、部屋をクリアしたときの音)
	constexpr const wchar_t* kStageDoneSound = L"Resources/Sounds/SE/press.mp3";
	constexpr const wchar_t* kGateOpenSound = L"Resources/Sounds/SE/floorClear.mp3";

	size_t WeaponCount(const Player* player) {
		return (player->GetWeapon() ? 1u : 0u) + (player->GetSubWeapon() ? 1u : 0u);
	}
}

const char* TutorialManager::StageKey(TutorialStage stage) {
	switch (stage) {
	case TutorialStage::Move:         return "Move";
	case TutorialStage::PickupWeapon: return "PickupWeapon";
	case TutorialStage::ShootDummy:   return "ShootDummy";
	case TutorialStage::PickupSecond: return "PickupSecond";
	case TutorialStage::SwapWeapon:   return "SwapWeapon";
	case TutorialStage::Dodge:        return "Dodge";
	case TutorialStage::Clear:        return "Clear";
	default:                          return "";
	}
}

const char* TutorialManager::StageLabel(TutorialStage stage) {
	switch (stage) {
	case TutorialStage::Move:         return "歩く";
	case TutorialStage::PickupWeapon: return "武器を拾う";
	case TutorialStage::ShootDummy:   return "ダミーを撃つ";
	case TutorialStage::PickupSecond: return "2本目の武器を拾う";
	case TutorialStage::SwapWeapon:   return "武器を持ち替える";
	case TutorialStage::Dodge:        return "回避で穴を越える";
	case TutorialStage::Clear:        return "クリア";
	default:                          return "?";
	}
}

void TutorialManager::Enter(bool isTutorialRoom, Player* player, EnemyManager* enemyManager) {
	isActive_ = isTutorialRoom;
	stage_ = TutorialStage::Move;
	gateOpenTimer_ = 0.0f;
	hasDodgeMarker_ = false;

	// チュートリアル中だけ、穴に落ちてもダメージを受けない
	player->SetFallDamageEnabled(!isActive_);
	if (!isActive_) { return; }

	// 武器なしで始める
	player->ClearWeapons();

	// 回避の目印
	Vector3 position;
	if (FindMarker(kDodgeMarkerTag, position)) {
		hasDodgeMarker_ = true;
		dodgeMarker_ = ToXZ(position);
	}

	BeginStage(player, enemyManager);
}

void TutorialManager::PlaceRoomObjects(ItemManager* itemManager, EnemyManager* enemyManager, WeaponManager* weaponManager) {
	if (!isActive_) { return; }

	// 床の武器とダミーの敵(どちらも次の更新で出る)
	Vector3 position;
	if (FindMarker(kFirstWeaponMarkerTag, position)) { itemManager->SetSpawn(position, kFirstWeaponName); }
	if (FindMarker(kSecondWeaponMarkerTag, position)) { itemManager->SetSpawn(position, kSecondWeaponName); }
	if (FindMarker(kDummyMarkerTag, position)) { enemyManager->RequestSpawn(position, weaponManager, kDummyEnemyName, true); }
}

bool TutorialManager::FindMarker(const char* tag, Vector3& position) {
	auto& scene = GameContext::GetInstance().Scene();
	for (Model* marker : scene.FindModelsByTag(tag)) {
		position = marker->GetTransform().translate;
		return true;
	}
	return false;
}

void TutorialManager::Update(Player* player, EnemyManager* enemyManager, EffectManager* effectManager, float deltaTime) {
	UpdateOpeningGates(deltaTime);
	if (!isActive_ || stage_ == TutorialStage::Clear) { return; }

	// 歩いた距離
	const Vector2 pos = ToXZ(player->GetTransform().translate);
	const float step = Length(pos - lastPlayerPos_);
	if (step <= kMaxMoveStep) { movedDistance_ += step; }
	lastPlayerPos_ = pos;

	if (IsStageDone(player, enemyManager)) {
		CompleteStage(player, enemyManager, effectManager);
	}
}

void TutorialManager::Skip(Player* player, EnemyManager* enemyManager, EffectManager* effectManager) {
	if (!isActive_ || stage_ == TutorialStage::Clear) { return; }
	CompleteStage(player, enemyManager, effectManager);
}

bool TutorialManager::IsStageDone(Player* player, EnemyManager* enemyManager) const {
	switch (stage_) {
	case TutorialStage::Move:
		return movedDistance_ >= kMoveDistance;

	case TutorialStage::PickupWeapon:
		// 武器なしで始めるので、1本持ったら終わり
		return WeaponCount(player) >= 1;

	case TutorialStage::ShootDummy: {
		// ダミー(部屋の敵)に当てた、または倒した
		const std::vector<Enemy*> enemies = enemyManager->GetEnemies();
		if (enemies.size() < startEnemyCount_) { return true; }
		for (const Enemy* enemy : enemies) {
			if (enemy->GetHP() < enemy->GetMaxHP()) { return true; }
		}
		return false;
	}

	case TutorialStage::PickupSecond:
		// 先に拾っていても進めるよう、2本持っているかだけを見る
		return WeaponCount(player) >= 2;

	case TutorialStage::SwapWeapon:
		// 段階を始めたときの2本が入れ替わった
		return startMain_ && startSub_ &&
			player->GetWeapon() == startSub_ && player->GetSubWeapon() == startMain_;

	case TutorialStage::Dodge: {
		// 目印がない部屋データなら、この段階は飛ばす
		if (!hasDodgeMarker_) { return true; }
		const Vector2 pos = ToXZ(player->GetTransform().translate);
		return pos.y >= dodgeMarker_.y + kDodgePassDistance;
	}

	default:
		return false;
	}
}

void TutorialManager::CompleteStage(Player* player, EnemyManager* enemyManager, EffectManager* effectManager) {
	const bool isGateOpened = OpenGates(stage_, effectManager);
	stage_ = TutorialStage(int(stage_) + 1);
	BeginStage(player, enemyManager);

	// 終えた合図の音
	const bool isFinished = stage_ == TutorialStage::Clear;
	GameContext::GetInstance().Audio().SoundPlay(isGateOpened || isFinished ? kGateOpenSound : kStageDoneSound, false);
}

void TutorialManager::BeginStage(Player* player, EnemyManager* enemyManager) {
	startMain_ = player->GetWeapon();
	startSub_ = player->GetSubWeapon();
	startEnemyCount_ = enemyManager->GetEnemies().size();
	movedDistance_ = 0.0f;
	lastPlayerPos_ = ToXZ(player->GetTransform().translate);
}

bool TutorialManager::OpenGates(TutorialStage stage, EffectManager* effectManager) {
	auto& scene = GameContext::GetInstance().Scene();
	std::vector<Vector3> positions;
	for (InstancedModel* gate : scene.FindInstancedModelsByTag(kTutorialGateTag)) {
		if (gate->group != StageKey(stage)) { continue; }
		// 通れるようにする(マップは毎フレーム、タグから作り直される)。大きさは UpdateOpeningGates で縮める
		gate->tag = kTutorialGateOpenTag;
		for (const Transform& t : gate->GetTransforms()) { positions.push_back(t.translate); }
	}
	if (positions.empty()) { return false; }

	gateOpenTimer_ = kGateOpenTime;
	if (effectManager) { effectManager->SpawnBarrierEffect(positions, false); }
	return true;
}

void TutorialManager::UpdateOpeningGates(float deltaTime) {
	if (gateOpenTimer_ <= 0.0f) { return; }
	gateOpenTimer_ = (std::max)(gateOpenTimer_ - deltaTime, 0.0f);

	const float scale = kGateSize * (gateOpenTimer_ / kGateOpenTime);
	auto& scene = GameContext::GetInstance().Scene();
	for (InstancedModel* gate : scene.FindInstancedModelsByTag(kTutorialGateOpenTag)) {
		for (int i = 0; i < gate->GetNumInstance(); ++i) {
			// 前に開けて縮み終わったゲートは、小さいまま(大きくしない)
			const float current = gate->GetTransforms()[i].scale.x;
			const float next = (std::min)(current, scale);
			gate->SetScale(i, Vector3{ next, next, next });
		}
	}
}
