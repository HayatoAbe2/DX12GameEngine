#include "Data/FloorConfigSerializer.h"
#include "Data/JsonFormat.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace {

using json = nlohmann::json;
using ojson = nlohmann::ordered_json;

// float を最短の表記で数値にする(EnemySerializer と同じ)
ojson F(float v) {
	if (!std::isfinite(v)) { return 0.0; }
	char buffer[64];
	const auto result = std::to_chars(buffer, buffer + sizeof(buffer), v);
	std::string text(buffer, result.ptr);
	if (text.find_first_of(".eE") == std::string::npos) { text += ".0"; }
	return ojson::parse(text);
}

template <typename T>
T Get(const json& j, const char* key, T defaultValue) {
	const auto it = j.find(key);
	if (it == j.end()) { return defaultValue; }
	try {
		return it->get<T>();
	} catch (...) {
		return defaultValue;
	}
}

// 報酬の確率
void ReadReward(const json& j, RewardRate& r) {
	if (!j.is_object()) { return; }

	const auto kind = j.find("kind");
	if (kind != j.end() && kind->is_object()) {
		r.money = Get(*kind, "Money", r.money);
		r.weapon = Get(*kind, "Weapon", r.weapon);
		r.passive = Get(*kind, "Passive", r.passive);
		r.heal = Get(*kind, "Heal", r.heal);
	}
	const auto rarity = j.find("rarity");
	if (rarity != j.end() && rarity->is_object()) {
		r.common = Get(*rarity, "Common", r.common);
		r.rare = Get(*rarity, "Rare", r.rare);
		r.epic = Get(*rarity, "Epic", r.epic);
		r.legendary = Get(*rarity, "Legendary", r.legendary);
	}
	r.moneyAmount = Get(j, "moneyAmount", r.moneyAmount);
}

ojson WriteReward(const RewardRate& r) {
	ojson j = ojson::object();
	j["kind"] = { { "Money", F(r.money) }, { "Weapon", F(r.weapon) }, { "Passive", F(r.passive) }, { "Heal", F(r.heal) } };
	j["rarity"] = { { "Common", F(r.common) }, { "Rare", F(r.rare) }, { "Epic", F(r.epic) }, { "Legendary", F(r.legendary) } };
	j["moneyAmount"] = r.moneyAmount;
	return j;
}

// ショップの価格
void ReadShopPrices(const json& j, ShopPrices& s) {
	if (!j.is_object()) { return; }

	const auto weapon = j.find("weapon");
	if (weapon != j.end() && weapon->is_object()) {
		s.common = Get(*weapon, "Common", s.common);
		s.rare = Get(*weapon, "Rare", s.rare);
		s.epic = Get(*weapon, "Epic", s.epic);
		s.legendary = Get(*weapon, "Legendary", s.legendary);
	}
	s.passiveChoice = Get(j, "passiveChoice", s.passiveChoice);
	s.minRate = Get(j, "minRate", s.minRate);
	s.maxRate = Get(j, "maxRate", s.maxRate);
}

ojson WriteShopPrices(const ShopPrices& s) {
	ojson j = ojson::object();
	j["weapon"] = { { "Common", s.common }, { "Rare", s.rare }, { "Epic", s.epic }, { "Legendary", s.legendary } };
	j["passiveChoice"] = s.passiveChoice;
	j["minRate"] = F(s.minRate);
	j["maxRate"] = F(s.maxRate);
	return j;
}

} // namespace

namespace FloorConfigSerializer {

FloorConfig FromJson(const json& j) {
	FloorConfig c{};
	if (!j.is_object()) { return c; }

	if (j.contains("bossDepth")) {
		c.bossDepth = Get(j, "bossDepth", c.bossDepth);
	} else if (j.contains("goalDepth")) {
		// 古い形式: ゴールの1つ前をボス(最後の部屋)にする
		c.bossDepth = Get(j, "goalDepth", c.bossDepth + 1) - 1;
	}

	// 固定の部屋(ファイルに書かれていれば、既定の内容は置き換える)
	const auto fixed = j.find("fixedRooms");
	if (fixed != j.end() && fixed->is_array()) {
		c.fixedRooms.clear();
		for (const auto& item : *fixed) {
			if (!item.is_object()) { continue; }

			FixedRoom room;
			room.depth = Get(item, "depth", 1);
			room.type = RoomType::Shop;
			ParseRoomType(Get<std::string>(item, "type", ""), room.type);
			// ボス・ゴールの固定は古い形式(ボスは bossDepth で決まる)。読み飛ばす
			if (room.type == RoomType::Boss || room.type == RoomType::Goal) { continue; }
			c.fixedRooms.push_back(room);
		}
	}

	// 部屋タイプの確率(書かれたタイプだけ上書きする)
	const auto rates = j.find("roomRates");
	if (rates != j.end() && rates->is_object()) {
		for (auto& rate : c.roomRates) {
			const auto it = rates->find(RoomTypeKey(rate.type));
			if (it == rates->end() || !it->is_object()) { continue; }
			rate.weight = Get(*it, "weight", rate.weight);
			rate.repeatMultiplier = Get(*it, "repeatMultiplier", rate.repeatMultiplier);
			rate.minDepth = Get(*it, "minDepth", rate.minDepth);
		}
	}

	// 報酬の確率
	const auto rewards = j.find("rewards");
	if (rewards != j.end() && rewards->is_object()) {
		for (RoomType type : { RoomType::Combat, RoomType::Elite, RoomType::Boss }) {
			const auto it = rewards->find(RoomTypeKey(type));
			if (it != rewards->end()) { ReadReward(*it, c.RewardOf(type)); }
		}
	}

	// 敵の基本の数(ファイルに書かれていれば、既定の内容は置き換える)
	const auto enemyCounts = j.find("enemyCounts");
	if (enemyCounts != j.end() && enemyCounts->is_array()) {
		c.enemyCounts.clear();
		for (const auto& item : *enemyCounts) {
			if (!item.is_object()) { continue; }
			EnemyCountStep step;
			step.minDepth = Get(item, "minDepth", step.minDepth);
			step.count = Get(item, "count", step.count);
			c.enemyCounts.push_back(step);
		}
	}

	// 敵1体が落とすお金の基本の額
	c.enemyMoney = Get(j, "enemyMoney", c.enemyMoney);

	// ショップの価格
	const auto shopPrices = j.find("shopPrices");
	if (shopPrices != j.end()) { ReadShopPrices(*shopPrices, c.shopPrices); }

	// 難易度(1〜5の順の配列。書かれた分だけ上書きする)
	const auto difficulties = j.find("difficulties");
	if (difficulties != j.end() && difficulties->is_array()) {
		const size_t n = (std::min)(difficulties->size(), c.difficulties.size());
		for (size_t i = 0; i < n; ++i) {
			const json& item = (*difficulties)[i];
			if (!item.is_object()) { continue; }
			DifficultyLevel& d = c.difficulties[i];
			d.weight = Get(item, "weight", d.weight);
			d.enemyCountRate = Get(item, "enemyCountRate", d.enemyCountRate);
			d.damageRate = Get(item, "damageRate", d.damageRate);
			d.hpRate = Get(item, "hpRate", d.hpRate);
			d.moneyRate = Get(item, "moneyRate", d.moneyRate);
			ParseRoomSize(Get<std::string>(item, "roomSize", ""), d.roomSize); // 書かれていなければ既定のまま
			d.minDepth = Get(item, "minDepth", d.minDepth);
		}
	}

	// 大きさごとの戦闘部屋(書かれた大きさだけ置き換える)
	const auto combatRooms = j.find("combatRooms");
	if (combatRooms != j.end() && combatRooms->is_object()) {
		for (int i = 0; i < kRoomSizeCount; ++i) {
			c.combatRooms[i] = Get(*combatRooms, RoomSizeKey(RoomSize(i)), c.combatRooms[i]);
		}
	}

	return c;
}

ojson ToJson(const FloorConfig& c) {
	ojson j = ojson::object();
	j["bossDepth"] = c.bossDepth;

	std::vector<FixedRoom> fixed = c.fixedRooms;
	std::stable_sort(fixed.begin(), fixed.end(), [](const FixedRoom& a, const FixedRoom& b) { return a.depth < b.depth; });
	j["fixedRooms"] = ojson::array();
	for (const auto& room : fixed) {
		j["fixedRooms"].push_back({ { "depth", room.depth }, { "type", RoomTypeKey(room.type) } });
	}

	j["roomRates"] = ojson::object();
	for (const auto& rate : c.roomRates) {
		j["roomRates"][RoomTypeKey(rate.type)] = {
			{ "weight", F(rate.weight) },
			{ "repeatMultiplier", F(rate.repeatMultiplier) },
			{ "minDepth", rate.minDepth } };
	}

	j["rewards"] = ojson::object();
	for (RoomType type : { RoomType::Combat, RoomType::Elite, RoomType::Boss }) {
		j["rewards"][RoomTypeKey(type)] = WriteReward(c.RewardOf(type));
	}

	std::vector<EnemyCountStep> enemyCounts = c.enemyCounts;
	std::stable_sort(enemyCounts.begin(), enemyCounts.end(), [](const EnemyCountStep& a, const EnemyCountStep& b) { return a.minDepth < b.minDepth; });
	j["enemyCounts"] = ojson::array();
	for (const auto& step : enemyCounts) {
		j["enemyCounts"].push_back({ { "minDepth", step.minDepth }, { "count", step.count } });
	}

	j["enemyMoney"] = c.enemyMoney;

	j["shopPrices"] = WriteShopPrices(c.shopPrices);

	j["difficulties"] = ojson::array();
	for (size_t i = 0; i < c.difficulties.size(); ++i) {
		const DifficultyLevel& d = c.difficulties[i];
		j["difficulties"].push_back({
			{ "level", int(i) + kMinDifficulty }, // 読み込みでは使わない(見やすさのため)
			{ "weight", F(d.weight) },
			{ "enemyCountRate", F(d.enemyCountRate) },
			{ "damageRate", F(d.damageRate) },
			{ "hpRate", F(d.hpRate) },
			{ "moneyRate", F(d.moneyRate) },
			{ "roomSize", RoomSizeKey(d.roomSize) },
			{ "minDepth", d.minDepth } });
	}

	j["combatRooms"] = ojson::object();
	for (int i = 0; i < kRoomSizeCount; ++i) {
		std::vector<int> rooms = c.combatRooms[i];
		std::sort(rooms.begin(), rooms.end());
		j["combatRooms"][RoomSizeKey(RoomSize(i))] = rooms;
	}
	return j;
}

std::vector<DataIssue> Validate(const FloorConfig& c) {
	std::vector<DataIssue> issues;
	auto error = [&](std::string m) { issues.push_back({ true, std::move(m) }); };
	auto warn = [&](std::string m) { issues.push_back({ false, std::move(m) }); };

	// ボス部屋(最後の部屋)の階層
	if (c.bossDepth < 1) {
		error("ボス部屋の階層は1以上にしてください");
	} else if (c.bossDepth > kMaxBossDepth) {
		error("ボス部屋の階層は" + std::to_string(kMaxBossDepth) + "以下にしてください");
	}

	// 固定の部屋
	for (size_t i = 0; i < c.fixedRooms.size(); ++i) {
		const FixedRoom& room = c.fixedRooms[i];
		const std::string name = std::to_string(room.depth) + "階層の固定";

		if (room.depth < 1 || room.depth >= c.bossDepth) {
			error(name + ": 階層は 1 〜 " + std::to_string(max(c.bossDepth - 1, 1)) + " にしてください(最後の階層はボスです)");
		}
		if (room.type == RoomType::Start || room.type == RoomType::Boss || room.type == RoomType::Goal) {
			error(name + ": スタートとボスは固定できません(ボスはボス部屋の階層で決まります)");
		}
		for (size_t k = 0; k < i; ++k) {
			if (c.fixedRooms[k].depth == room.depth) {
				error(name + ": 同じ階層に複数の固定があります");
				break;
			}
		}
	}

	// 部屋タイプの確率
	bool anyWeight = false;
	for (const auto& rate : c.roomRates) {
		const std::string name = std::string(RoomTypeLabel(rate.type)) + "の確率";
		if (rate.weight < 0.0f) { error(name + ": 重みは0以上にしてください"); }
		if (rate.repeatMultiplier < 0.0f) { error(name + ": 連続の補正は0以上にしてください"); }
		if (rate.minDepth < 1) { error(name + ": 出現開始階層は1以上にしてください"); }
		if (rate.weight > 0.0f) { anyWeight = true; }
	}
	if (!anyWeight) {
		error("ランダムに選ばれる部屋の重みが全て0です");
	}

	// 報酬の確率
	for (RoomType type : { RoomType::Combat, RoomType::Elite, RoomType::Boss }) {
		const RewardRate& r = c.RewardOf(type);
		const std::string name = std::string(RoomTypeLabel(type)) + "の報酬";

		if (r.money < 0.0f || r.weapon < 0.0f || r.passive < 0.0f || r.heal < 0.0f ||
			r.common < 0.0f || r.rare < 0.0f || r.epic < 0.0f || r.legendary < 0.0f) {
			error(name + ": 重みは0以上にしてください");
		}
		if (r.money + r.weapon + r.passive + r.heal <= 0.0f) {
			error(name + ": 報酬の種類の重みが全て0です");
		}
		if (r.weapon > 0.0f && r.common + r.rare + r.epic + r.legendary <= 0.0f) {
			warn(name + ": 武器が出る設定ですが、レアリティの重みが全て0です(Commonになります)");
		}
		if (r.moneyAmount < 0) { error(name + ": お金の額は0以上にしてください"); }
		if (r.money > 0.0f && r.moneyAmount == 0) { warn(name + ": お金が出る設定ですが、額が0です"); }
	}

	// 敵の基本の数
	if (c.enemyCounts.empty()) { error("敵の基本の数が1つも設定されていません"); }
	for (size_t i = 0; i < c.enemyCounts.size(); ++i) {
		const EnemyCountStep& step = c.enemyCounts[i];
		const std::string name = "敵の基本の数(" + std::to_string(step.minDepth) + "階層から)";
		if (step.minDepth < 1) { error(name + ": 開始階層は1以上にしてください"); }
		if (step.count < 1) { error(name + ": 数は1以上にしてください"); }
		for (size_t k = 0; k < i; ++k) {
			if (c.enemyCounts[k].minDepth == step.minDepth) {
				error(name + ": 同じ開始階層の設定が複数あります");
				break;
			}
		}
	}
	if (!c.enemyCounts.empty() && std::none_of(c.enemyCounts.begin(), c.enemyCounts.end(),
		[](const EnemyCountStep& step) { return step.minDepth <= 1; })) {
		warn("1階層からの敵の基本の数がありません(いちばん浅い設定の数になります)");
	}

	// 敵が落とすお金
	if (c.enemyMoney < 0) { error("敵が落とすお金は0以上にしてください"); }

	// ショップの価格
	{
		const ShopPrices& s = c.shopPrices;
		const int prices[] = { s.common, s.rare, s.epic, s.legendary, s.passiveChoice };
		if (std::any_of(std::begin(prices), std::end(prices), [](int price) { return price < 0; })) {
			error("ショップの価格は0以上にしてください");
		}
		if (s.minRate < 0.0f) { error("ショップの値段のばらつきは0以上にしてください"); }
		if (s.minRate > s.maxRate) { error("ショップの値段のばらつきは、最小を最大以下にしてください"); }
		const int highest = *std::max_element(std::begin(prices), std::end(prices));
		if (float(highest) * s.maxRate > float(kMaxShopPrice)) {
			warn("ショップの値段が" + std::to_string(kMaxShopPrice) + "を超えることがあります(超えた分は" + std::to_string(kMaxShopPrice) + "になります)");
		}
	}

	// 難易度
	bool anyDifficulty = false;
	for (size_t i = 0; i < c.difficulties.size(); ++i) {
		const DifficultyLevel& d = c.difficulties[i];
		const std::string name = "難易度" + std::to_string(int(i) + kMinDifficulty);
		if (d.weight < 0.0f) { error(name + ": 重みは0以上にしてください"); }
		if (d.enemyCountRate <= 0.0f) { error(name + ": 出現数の倍率は0より大きくしてください"); }
		if (d.damageRate < 0.0f) { error(name + ": 攻撃力の倍率は0以上にしてください"); }
		if (d.hpRate <= 0.0f) { error(name + ": HPの倍率は0より大きくしてください"); }
		if (d.moneyRate < 0.0f) { error(name + ": お金の倍率は0以上にしてください"); }
		if (d.minDepth < 1) { error(name + ": 出現開始階層は1以上にしてください"); }
		if (d.weight > 0.0f) { anyDifficulty = true; }
	}
	if (!anyDifficulty) {
		warn("難易度の重みが全て0です(全て難易度" + std::to_string(kBaseDifficulty) + "になります)");
	}

	if (anyDifficulty && std::none_of(c.difficulties.begin(), c.difficulties.end(),
		[](const DifficultyLevel& d) { return d.weight > 0.0f && d.minDepth <= 1; })) {
		warn("1階層から出る難易度がありません(出る階層までは難易度" + std::to_string(kBaseDifficulty) + "になります)");
	}

	// 大きさごとの戦闘部屋
	bool anyCombatRoom = false;
	for (const auto& rooms : c.combatRooms) {
		if (!rooms.empty()) { anyCombatRoom = true; }
		for (int number : rooms) {
			if (number < 1) { error("戦闘部屋の番号は1以上にしてください"); }
		}
	}
	if (!anyCombatRoom) { error("戦闘部屋が1つも選ばれていません"); }
	for (int i = 0; i < kRoomSizeCount; ++i) {
		const RoomSize size = RoomSize(i);
		const bool isUsed = std::any_of(c.difficulties.begin(), c.difficulties.end(),
			[size](const DifficultyLevel& d) { return d.weight > 0.0f && d.roomSize == size; });
		if (anyCombatRoom && isUsed && c.combatRooms[i].empty()) {
			warn(std::string("大きさ「") + RoomSizeLabel(size) + "」の戦闘部屋がありません(近い大きさの部屋になります)");
		}
	}

	return issues;
}

bool Load(const std::string& path, FloorConfig& out) {
	std::ifstream file(path);
	if (!file.is_open()) {
		out = FloorConfig{}; // ファイルが無ければ既定値
		return true;
	}

	// 例外を出さずに読む(壊れていれば discarded になる)
	const json j = json::parse(file, nullptr, false);
	if (j.is_discarded() || !j.is_object()) { return false; }

	out = FromJson(j);
	return true;
}

bool Save(const std::string& path, const FloorConfig& config) {
	std::error_code ec;
	const std::filesystem::path p(path);
	if (p.has_parent_path()) { std::filesystem::create_directories(p.parent_path(), ec); }

	std::ofstream file(p);
	if (!file.is_open()) { return false; }
	file << DumpJson(ToJson(config)) << "\n";
	return file.good();
}

} // namespace FloorConfigSerializer
