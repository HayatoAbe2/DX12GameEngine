#include "TuningRegistry.h"
#include "Effect/ShotCooldown/ShotCooldownTuning.h"
#include "Objects/Character/CharacterTuning.h"
#include "Objects/Character/Enemy/EnemyTuning.h"
#include "Objects/Character/Player/PlayerTuning.h"
#include "Objects/Character/Status/Burn/BurnTuning.h"
#include "Objects/Character/Status/Freeze/FreezeTuning.h"
#include "Objects/Character/Status/Slow/SlowTuning.h"

#include "Scene/GameScene/CameraTuning.h"
#include "UI/BossCutIn/BossCutInTuning.h"

void RegisterAllTuning() {
	// キャラクター
	PlayerTuning::Get();
	EnemyTuning::Get();
	CharacterTuning::Get();

	// 状態異常
	BurnTuning::Get();
	FreezeTuning::Get();
	SlowTuning::Get();


	// カメラ・表示
	CameraTuning::Get();
	BossCutInTuning::Get();
	ShotCooldownTuning::Get();
}
