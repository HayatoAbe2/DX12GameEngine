#include "RunLogger.h"
#include "RunStats/RunStats.h"
#include <Externals/nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <format>

namespace {
	using ojson = nlohmann::ordered_json;

	// ビルドで作られるフォルダ: (実行ディレクトリの1つ上)/generated
	// エンジンのログ(generated/logs)と同じ場所の決め方にしている
	std::filesystem::path GeneratedDirectory() {
		return std::filesystem::current_path().parent_path() / "generated";
	}

	const char* RoomTypeName(RoomType type) {
		switch (type) {
		case RoomType::Start:  return "Start";
		case RoomType::Combat: return "Combat";
		case RoomType::Elite:  return "Elite";
		case RoomType::Shop:   return "Shop";
		case RoomType::Event:  return "Event";
		case RoomType::Boss:   return "Boss";
		case RoomType::Goal:   return "Goal";
		case RoomType::Tutorial: return "Tutorial";
		default:               return "Unknown";
		}
	}

	const char* EndReasonName(RunLogger::EndReason reason) {
		switch (reason) {
		case RunLogger::EndReason::Clear: return "clear";
		case RunLogger::EndReason::Death: return "death";
		default:                          return "quit";
		}
	}

	// 小数第2位までに丸める(ログを読みやすくする)
	double R(float v) { return std::round(double(v) * 100.0) / 100.0; }

	// 今の日時(ローカル時間)
	std::string Now(const char* format) {
		std::time_t t = std::time(nullptr);
		std::tm tm{};
		localtime_s(&tm, &t);
		char buffer[64];
		std::strftime(buffer, sizeof(buffer), format, &tm);
		return buffer;
	}

	ojson SnapshotJson(const RunLogger::Snapshot& s) {
		ojson j;
		j["hp"] = R(s.hp);
		j["maxHp"] = R(s.maxHp);
		j["money"] = s.money;
		j["mainWeapon"] = s.mainWeapon;
		j["subWeapon"] = s.subWeapon;
		j["passives"] = s.passives;
		return j;
	}

	// 内訳を {名前: {damage, ratio}} にする(多い順)
	ojson Breakdown(const std::map<std::string, float>& values) {
		std::vector<std::pair<std::string, float>> sorted(values.begin(), values.end());
		std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
		float total = 0.0f;
		for (const auto& [name, value] : sorted) { total += value; }

		ojson j = ojson::object();
		for (const auto& [name, value] : sorted) {
			j[name] = { { "damage", R(value) }, { "ratio", total > 0.0f ? R(value / total) : 0.0 } };
		}
		return j;
	}

	float Sum(const std::map<std::string, float>& values) {
		float total = 0.0f;
		for (const auto& [name, value] : values) { total += value; }
		return total;
	}
}

void RunLogger::WriteLine(const std::string& line) {
	if (!file_.is_open()) { return; }
	file_ << line << '\n';
	file_.flush();
}

void RunLogger::StartRun(uint32_t seed) {
	// 前のランが終わっていなければ閉じる
	if (file_.is_open()) { file_.close(); }

	seed_ = seed;
	startedAt_ = Now("%Y-%m-%d %H:%M:%S");
	room_ = RoomRecord{};
	inRoom_ = false;
	runDealt_.clear();
	runTaken_.clear();
	runKills_.clear();
	runFellKills_ = 0;
	roomCount_ = 0;
	lastDamageSource_.clear();
	lastDamageAttacker_.clear();
	isRunning_ = true;

	filePath_.clear();
	if (!enabled_) { return; }

	// generated がない環境(配布したゲームなど)では、ログのためにフォルダを作らない
	std::error_code ec;
	const std::filesystem::path generated = GeneratedDirectory();
	if (!std::filesystem::is_directory(generated, ec)) { return; }

	const std::filesystem::path dir = generated / "gameLogs";
	std::filesystem::create_directory(dir, ec);
	std::filesystem::path path = dir / std::format("run_{}_{}.jsonl", Now("%Y%m%d_%H%M%S"), seed);
	file_.open(path, std::ios::out | std::ios::trunc);
	// 表示用(UTF-8)
	std::u8string u8 = path.u8string();
	filePath_.assign(u8.begin(), u8.end());

	ojson j;
	j["type"] = "run_start";
	j["seed"] = seed;
	j["startedAt"] = startedAt_;
	WriteLine(j.dump());
}

void RunLogger::EnterRoom(const Snapshot& snapshot, int direction) {
	if (!isRunning_) { return; }
	room_ = RoomRecord{};
	room_.enter = snapshot;
	room_.direction = direction;
	room_.enterTime = RunStats::Get().playTime;
	inRoom_ = true;
}

void RunLogger::ExitRoom(const Snapshot& snapshot) {
	if (!isRunning_ || !inRoom_) { return; }
	WriteRoom(snapshot, "next");
	inRoom_ = false;
}

void RunLogger::WriteRoom(const Snapshot& snapshot, const std::string& result) {
	++roomCount_;

	int kills = 0;
	for (const auto& [name, count] : room_.kills) { kills += count; }

	ojson j;
	j["type"] = "room";
	j["index"] = roomCount_;
	j["depth"] = room_.enter.depth;
	j["roomType"] = RoomTypeName(room_.enter.roomType);
	j["difficulty"] = room_.enter.difficulty;
	j["direction"] = room_.direction;
	j["result"] = result;
	j["time"] = R(RunStats::Get().playTime - room_.enterTime);
	j["enter"] = SnapshotJson(room_.enter);
	j["exit"] = SnapshotJson(snapshot);		// 部屋を出るときの持ち物
	j["damageTaken"] = R(room_.damageTaken);
	j["hitsTaken"] = room_.hitsTaken;
	j["takenBySource"] = Breakdown(room_.takenBySource);
	j["kills"] = kills;
	j["fellKills"] = room_.fellKills;
	j["killsByEnemy"] = room_.kills;
	j["damageDealt"] = R(Sum(room_.dealtBySource));
	j["dealtBySource"] = Breakdown(room_.dealtBySource);
	WriteLine(j.dump());
}

void RunLogger::EndRun(EndReason reason, const Snapshot& snapshot) {
	if (!isRunning_) { return; }

	// 今いる部屋のぶん
	if (inRoom_) {
		WriteRoom(snapshot, EndReasonName(reason));
		inRoom_ = false;
	}

	const RunStats& stats = RunStats::Get();
	int kills = 0;
	for (const auto& [name, count] : runKills_) { kills += count; }

	ojson j;
	j["type"] = "run_end";
	j["seed"] = seed_;
	j["startedAt"] = startedAt_;
	j["endedAt"] = Now("%Y-%m-%d %H:%M:%S");
	j["result"] = EndReasonName(reason);
	j["playTime"] = R(stats.playTime);
	j["rooms"] = roomCount_;
	j["finalDepth"] = snapshot.depth;
	j["finalRoomType"] = RoomTypeName(snapshot.roomType);
	if (reason == EndReason::Death) {
		j["deathCause"] = { { "source", lastDamageSource_ }, { "attacker", lastDamageAttacker_ } };
	}
	j["kills"] = kills;
	j["fellKills"] = runFellKills_;
	j["killsByEnemy"] = runKills_;
	j["moneyEarned"] = stats.moneyEarned;
	j["final"] = SnapshotJson(snapshot);
	j["damageTaken"] = R(Sum(runTaken_));
	j["takenBySource"] = Breakdown(runTaken_);
	j["damageDealt"] = R(Sum(runDealt_));
	j["dealtBySource"] = Breakdown(runDealt_);
	WriteLine(j.dump());

	file_.close();
	isRunning_ = false;
}

void RunLogger::DealDamage(const std::string& source, float amount) {
	if (!isRunning_ || amount <= 0.0f) { return; }
	const std::string& key = source.empty() ? std::string("不明") : source;
	room_.dealtBySource[key] += amount;
	runDealt_[key] += amount;
}

void RunLogger::TakeDamage(const std::string& source, const std::string& attacker, float amount, float hpAfter, float maxHp) {
	if (!isRunning_ || amount <= 0.0f) { return; }
	const std::string key = source.empty() ? std::string("不明") : source;
	room_.damageTaken += amount;
	room_.hitsTaken++;
	room_.takenBySource[key] += amount;
	runTaken_[key] += amount;
	lastDamageSource_ = key;
	lastDamageAttacker_ = attacker;

	ojson j;
	j["type"] = "damage";
	j["time"] = R(RunStats::Get().playTime);
	j["depth"] = room_.enter.depth;
	j["roomType"] = RoomTypeName(room_.enter.roomType);
	j["source"] = key;
	j["attacker"] = attacker;
	j["amount"] = R(amount);
	j["hp"] = R(hpAfter);
	j["maxHp"] = R(maxHp);
	WriteLine(j.dump());
}

void RunLogger::Kill(const std::string& enemyName, bool fell) {
	if (!isRunning_) { return; }
	const std::string key = enemyName.empty() ? std::string("不明") : enemyName;
	room_.kills[key]++;
	runKills_[key]++;
	if (fell) {
		room_.fellKills++;
		runFellKills_++;
	}
}
