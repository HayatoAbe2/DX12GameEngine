#pragma once
#include "Map/Room/RoomData.h"
#include <cstdint>
#include <fstream>
#include <map>
#include <string>
#include <vector>

/// <summary>
/// プレイのログ(1ランで1ファイル、1行1レコードの JSON Lines)
///
/// 出力先: (実行ディレクトリの1つ上)/generated/gameLogs/run_日時_シード.jsonl
/// generated フォルダがなければ書かない(ログのためにフォルダは作らない)
/// レコードの種類("type"):
///   run_start  … ランの開始(シード・日時)
///   damage     … プレイヤーが受けたダメージ1回ぶん
///   room       … 部屋を出たとき(部屋での時間・被ダメージ・撃破・与ダメージの内訳・持ち物)
///   run_end    … ランの終わり(結果・死因・与ダメージの内訳と割合など)
/// </summary>
class RunLogger {
public:
	// ある時点の状態(GameScene が作って渡す)
	struct Snapshot {
		int depth = 0;
		RoomType roomType = RoomType::Start;
		int difficulty = 0;
		float hp = 0.0f;
		float maxHp = 0.0f;
		int money = 0;
		std::string mainWeapon;
		std::string subWeapon;
		std::vector<std::string> passives;
	};

	// ランの終わり方
	enum class EndReason { Clear, Death, Quit };

	static RunLogger& Get() {
		static RunLogger instance;
		return instance;
	}

	// ログを取るか(切ると何も書かない)
	void SetEnabled(bool enabled) { enabled_ = enabled; }
	bool IsEnabled() const { return enabled_; }
	// 今書いているファイル
	const std::string& GetFilePath() const { return filePath_; }

	// ---- 流れ ----
	void StartRun(uint32_t seed);
	// 部屋に入った(direction: 入った方向。最初の部屋は -1)
	void EnterRoom(const Snapshot& snapshot, int direction);
	// 部屋を出た(次の部屋へ)
	void ExitRoom(const Snapshot& snapshot);
	// ランが終わった(今の部屋の記録も書く)
	void EndRun(EndReason reason, const Snapshot& snapshot);

	// ---- できごと ----
	// 敵に与えたダメージ(source: 武器名・パッシブ名など)
	void DealDamage(const std::string& source, float amount);
	// プレイヤーが受けたダメージ(source: 攻撃の種類 attacker: 敵の種類)
	void TakeDamage(const std::string& source, const std::string& attacker, float amount, float hpAfter, float maxHp);
	// 敵を倒した(fell: 穴に落ちた)
	void Kill(const std::string& enemyName, bool fell);

private:
	RunLogger() = default;

	// 部屋のぶんを集計して書く(result: "next" / "clear" / "death" / "quit")
	void WriteRoom(const Snapshot& snapshot, const std::string& result);
	// 1行書く(書いたらすぐ保存するので、途中で落ちても残る)
	void WriteLine(const std::string& line);

	bool enabled_ = true;
	bool isRunning_ = false;
	std::ofstream file_;
	std::string filePath_;
	uint32_t seed_ = 0;
	std::string startedAt_;

	// ---- 今の部屋 ----
	struct RoomRecord {
		Snapshot enter;
		int direction = -1;
		float enterTime = 0.0f;
		float damageTaken = 0.0f;
		int hitsTaken = 0;
		std::map<std::string, float> takenBySource;
		std::map<std::string, float> dealtBySource;
		std::map<std::string, int> kills;
		int fellKills = 0;
	};
	RoomRecord room_;
	bool inRoom_ = false;

	// ---- ラン全体 ----
	std::map<std::string, float> runDealt_;
	std::map<std::string, float> runTaken_;
	std::map<std::string, int> runKills_;
	int runFellKills_ = 0;
	int roomCount_ = 0;
	std::string lastDamageSource_;		// 死因用
	std::string lastDamageAttacker_;
};
