#include "Editor/FloorEditor/FloorEditor.h"
#include "Data/FloorConfigSerializer.h"
#include "Data/JsonFormat.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <set>

#ifdef USE_IMGUI
#include "imgui.h"
#include "Editor/EditorUtil.h"
#endif

namespace {

// 部屋ファイルのフォルダ(FloorGenerator::LoadRoom と同じ)
constexpr const char* kRoomDir = "Resources/Debug/SceneEditor/";

// 戦闘部屋のファイルを探す番号の上限
constexpr int kMaxCombatRoomNumber = 99;

// 敵の基本の数の上限(入力ミスで大量に出ないように)
constexpr int kMaxBaseEnemyCount = 30;

// 敵が落とすお金の基本の額の上限と、入力欄の幅
constexpr int kMaxEnemyMoney = 9999;
constexpr float kEnemyMoneyInputWidth = 140.0f;

// ショップの価格の列の幅と、値段のばらつきの上限・入力欄の幅
constexpr float kShopItemColumnWidth = 190.0f;
constexpr float kShopPriceColumnWidth = 110.0f;
constexpr float kMaxShopPriceRate = 10.0f;
constexpr float kShopRateInputWidth = 80.0f;

std::string CombatRoomPath(int number) {
	return std::string(kRoomDir) + RoomFilePrefix(RoomType::Combat) + std::to_string(number) + ".json";
}

} // namespace

FloorEditor::FloorEditor(const std::string& filePath) : path_(filePath) {
	Load();
	status_.clear();
}

void FloorEditor::ScanCombatRooms() {
	combatRoomFiles_.clear();
	for (int number = 1; number <= kMaxCombatRoomNumber; ++number) {
		std::error_code ec;
		if (std::filesystem::exists(CombatRoomPath(number), ec)) { combatRoomFiles_.push_back(number); }
	}
}

void FloorEditor::Load() {
	ScanCombatRooms();

	FloorConfig loaded;
	if (!FloorConfigSerializer::Load(path_, loaded)) {
		status_ = "読み込めません(JSONが壊れています): " + path_;
		return;
	}
	config_ = std::move(loaded);
	history_.Reset(Snapshot());
	status_ = "読み込みました";
}

bool FloorEditor::Save() {
	if (!FloorConfigSerializer::Save(path_, config_)) {
		status_ = "書き込めません: " + path_;
		return false;
	}

	// ファイルと同じく、固定の部屋と敵の基本の数を階層順にそろえる
	std::stable_sort(config_.fixedRooms.begin(), config_.fixedRooms.end(),
		[](const FixedRoom& a, const FixedRoom& b) { return a.depth < b.depth; });
	std::stable_sort(config_.enemyCounts.begin(), config_.enemyCounts.end(),
		[](const EnemyCountStep& a, const EnemyCountStep& b) { return a.minDepth < b.minDepth; });

	// 並べ替えたあとの内容を、保存済みとして記録する
	history_.Commit(Snapshot());
	history_.MarkSaved();
	status_ = "保存しました。次の部屋から反映されます";
	if (onApplied_) { onApplied_(); }
	return true;
}

std::string FloorEditor::Snapshot() const {
	return DumpJson(FloorConfigSerializer::ToJson(config_));
}

std::vector<DataIssue> FloorEditor::CollectIssues() const {
	std::vector<DataIssue> issues = FloorConfigSerializer::Validate(config_);

	// 使われる可能性のある部屋タイプの、部屋ファイルがあるか
	std::set<int> used = { int(RoomType::Start), int(RoomType::Boss) };
	for (const auto& fixed : config_.fixedRooms) { used.insert(int(fixed.type)); }
	for (const auto& rate : config_.roomRates) {
		if (rate.weight > 0.0f) { used.insert(int(rate.type)); }
	}
	used.erase(int(RoomType::Combat)); // 戦闘部屋は、下で使う番号を全て調べる
	for (const auto& rooms : config_.combatRooms) {
		for (int number : rooms) {
			if (std::find(combatRoomFiles_.begin(), combatRoomFiles_.end(), number) == combatRoomFiles_.end()) {
				issues.push_back({ true, "戦闘部屋のファイルがありません: " + CombatRoomPath(number) });
			}
		}
	}
	for (int t : used) {
		const std::string file = std::string(kRoomDir) + RoomFilePrefix(RoomType(t)) + "1.json";
		std::error_code ec;
		if (!std::filesystem::exists(file, ec)) {
			issues.push_back({ false, std::string(RoomTypeLabel(RoomType(t))) + "の部屋ファイルがありません: " + file });
		}
	}
	return issues;
}

void FloorEditor::AddFixedRoom() {
	// まだ固定されていない、いちばん小さい階層
	int depth = 1;
	for (int d = 1; d < config_.bossDepth; ++d) {
		if (!config_.FixedTypeAt(d)) { depth = d; break; }
	}
	config_.fixedRooms.push_back({ depth, RoomType::Shop });
}

void FloorEditor::AddEnemyCount() {
	// いちばん深い設定の次の階層から、同じ数で始める
	EnemyCountStep added;
	int deepest = 0;
	for (const EnemyCountStep& step : config_.enemyCounts) {
		if (step.minDepth > deepest) {
			deepest = step.minDepth;
			added.count = step.count;
		}
	}
	added.minDepth = deepest + 1;
	config_.enemyCounts.push_back(added);
}

#ifdef USE_IMGUI

namespace {

// 固定できる種類(スタートと、最後の部屋のボスは除く)
constexpr RoomType kFixedTypes[] = { RoomType::Combat, RoomType::Elite, RoomType::Shop, RoomType::Event };

// 確率プレビューで選べる「直前の部屋」
constexpr RoomType kParentTypes[] = { RoomType::Start, RoomType::Combat, RoomType::Elite, RoomType::Shop, RoomType::Event };

const ImVec4 kFixedColor(0.5f, 0.8f, 1.0f, 1.0f);

// エディタ共通の部品
using EditorUtil::kWarnColor;
using EditorUtil::WeightRow;
using EditorUtil::Note;

} // namespace

void FloorEditor::Draw() {
	EditorUtil::Window window("フロアエディタ", ImVec2(660.0f, 700.0f));
	if (!window) { return; }

	const bool dirty = history_.dirty;
	const std::vector<DataIssue> issues = CollectIssues();
	hasError_ = EditorUtil::HasError(issues);

	EditorUtil::FileHeader(path_, dirty);

	if (EditorUtil::SaveButton("保存", hasError_)) { Save(); }
	ImGui::SameLine();
	if (EditorUtil::ReloadButton(dirty, openReloadPopup_)) { Load(); }
	ImGui::SameLine();
	if (ImGui::Button("既定値に戻す")) { config_ = FloorConfig{}; }
	if (onRegenerate_) {
		ImGui::SameLine();
		if (ImGui::Button("フロアを作り直す")) { openRegeneratePopup_ = true; }
	}

	EditorUtil::Status(status_);
	EditorUtil::DrawIssues(issues);
	ImGui::Separator();

	if (ImGui::BeginTabBar("floorTabs")) {
		if (ImGui::BeginTabItem("固定設定")) {
			DrawFixedTab();
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("確率設定")) {
			DrawRateTab();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}

	DrawPopups();

	// 操作が終わったタイミングで、変更を記録する(ドラッグ・入力中は記録しない)
	if (!ImGui::IsAnyItemActive()) {
		history_.Commit(Snapshot());
	}
}

void FloorEditor::DrawFixedTab() {
	// ボス部屋(最後の部屋)の階層
	ImGui::SeparatorText("ボス部屋(最後の部屋)");
	ImGui::SetNextItemWidth(140.0f);
	ImGui::InputInt("ボス部屋の階層", &config_.bossDepth);
	config_.bossDepth = std::clamp(config_.bossDepth, 1, kMaxBossDepth);
	ImGui::TextDisabled("ボスを倒して出口に入るとクリアです");
	ImGui::TextDisabled("部屋は、入る直前に次の分だけ作られます");

	// 階層ごとの固定
	ImGui::SeparatorText("固定出現階層");
	Note("確定で指定した種類の部屋になります。種類は部屋の中身(敵・報酬の抽選)にも使われます。");

	int removeIndex = -1;
	if (ImGui::BeginTable("fixed", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
		ImGui::TableSetupColumn("階層", ImGuiTableColumnFlags_WidthFixed, 110.0f);
		ImGui::TableSetupColumn("種類", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 60.0f);
		ImGui::TableHeadersRow();

		for (size_t i = 0; i < config_.fixedRooms.size(); ++i) {
			FixedRoom& room = config_.fixedRooms[i];
			ImGui::PushID(static_cast<int>(i));
			ImGui::TableNextRow();

			ImGui::TableSetColumnIndex(0);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputInt("##depth", &room.depth, 0, 0);

			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::BeginCombo("##type", RoomTypeLabel(room.type))) {
				for (RoomType type : kFixedTypes) {
					const bool selected = (type == room.type);
					if (ImGui::Selectable(RoomTypeLabel(type), selected)) { room.type = type; }
					if (selected) { ImGui::SetItemDefaultFocus(); }
				}
				ImGui::EndCombo();
			}

			ImGui::TableSetColumnIndex(2);
			if (ImGui::Button("削除")) { removeIndex = static_cast<int>(i); }
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	if (removeIndex >= 0) { config_.fixedRooms.erase(config_.fixedRooms.begin() + removeIndex); }

	if (ImGui::Button("追加")) { AddFixedRoom(); }

	// 階層ごとの内訳
	if (ImGui::TreeNodeEx("階層ごとの内訳", ImGuiTreeNodeFlags_DefaultOpen)) {
		const int last = (std::min)(config_.bossDepth, kMaxBossDepth);
		for (int depth = 1; depth <= last; ++depth) {
			if (depth >= config_.bossDepth) {
				ImGui::TextColored(kFixedColor, "%2d  %s(最後の部屋)", depth, RoomTypeLabel(RoomType::Boss));
			} else if (const auto fixed = config_.FixedTypeAt(depth)) {
				ImGui::TextColored(kFixedColor, "%2d  %s(固定)", depth, RoomTypeLabel(*fixed));
			} else {
				ImGui::Text("%2d  ランダム", depth);
			}
		}
		ImGui::TreePop();
	}
}

void FloorEditor::DrawRateTab() {
	// 部屋タイプの確率
	ImGui::SeparatorText("部屋タイプの確率");
	Note("ランダムに選ばれる部屋の重みです。固定した階層とボス部屋には使われません。");

	float total = 0.0f;
	for (const auto& rate : config_.roomRates) { total += (std::max)(rate.weight, 0.0f); }

	if (ImGui::BeginTable("rates", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
		ImGui::TableSetupColumn("種類");
		ImGui::TableSetupColumn("重み");
		ImGui::TableSetupColumn("連続の補正(倍)");
		ImGui::TableSetupColumn("出現開始階層");
		ImGui::TableSetupColumn("基本確率");
		ImGui::TableHeadersRow();

		for (size_t i = 0; i < config_.roomRates.size(); ++i) {
			RoomTypeRate& rate = config_.roomRates[i];
			ImGui::PushID(static_cast<int>(i));
			ImGui::TableNextRow();

			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(RoomTypeLabel(rate.type));

			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputFloat("##weight", &rate.weight, 0.0f, 0.0f, "%.1f");
			rate.weight = (std::max)(rate.weight, 0.0f);

			ImGui::TableSetColumnIndex(2);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputFloat("##repeat", &rate.repeatMultiplier, 0.0f, 0.0f, "%.2f");
			rate.repeatMultiplier = (std::max)(rate.repeatMultiplier, 0.0f);

			ImGui::TableSetColumnIndex(3);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputInt("##minDepth", &rate.minDepth, 0, 0);
			rate.minDepth = (std::max)(rate.minDepth, 1);

			ImGui::TableSetColumnIndex(4);
			if (total > 0.0f) { ImGui::Text("%.1f%%", (std::max)(rate.weight, 0.0f) / total * 100.0f); }
			else { ImGui::TextDisabled("-"); }

			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	Note("連続の補正: 直前の部屋が同じ種類のとき、その種類の重みに掛ける倍率です(1で補正なし、0で連続出現なし)。");
	Note("出現開始階層: この階層より前には選ばれません。");

	// 確率プレビュー(ゲームの抽選と同じ計算)
	if (ImGui::TreeNodeEx("確率プレビュー", ImGuiTreeNodeFlags_DefaultOpen)) {
		ImGui::SetNextItemWidth(120.0f);
		ImGui::InputInt("階層", &previewDepth_);
		previewDepth_ = (std::max)(previewDepth_, 1);

		ImGui::SetNextItemWidth(160.0f);
		if (ImGui::BeginCombo("直前の部屋", RoomTypeLabel(previewParent_))) {
			for (RoomType type : kParentTypes) {
				const bool selected = (type == previewParent_);
				if (ImGui::Selectable(RoomTypeLabel(type), selected)) { previewParent_ = type; }
				if (selected) { ImGui::SetItemDefaultFocus(); }
			}
			ImGui::EndCombo();
		}

		if (previewDepth_ >= config_.bossDepth) {
			ImGui::TextColored(kFixedColor, "%s(最後の部屋)", RoomTypeLabel(RoomType::Boss));
		} else if (const auto fixed = config_.FixedTypeAt(previewDepth_)) {
			ImGui::TextColored(kFixedColor, "%s(固定)", RoomTypeLabel(*fixed));
		} else {
			const std::vector<float> p = config_.RoomTypeProbabilities(previewDepth_, previewParent_);
			if (std::all_of(p.begin(), p.end(), [](float v) { return v <= 0.0f; })) {
				ImGui::TextColored(kWarnColor, "抽選できる部屋がないため、%sになります", RoomTypeLabel(RoomType::Combat));
			} else {
				for (size_t i = 0; i < p.size(); ++i) {
					ImGui::Text("%s  %.1f%%", RoomTypeLabel(config_.roomRates[i].type), p[i] * 100.0f);
				}
			}
		}
		ImGui::TreePop();
	}

	DrawEnemyCounts();
	DrawEnemyMoney();
	DrawShopPrices();

	// 難易度
	ImGui::SeparatorText("戦闘部屋の難易度");
	Note("通常の戦闘部屋だけに、部屋の予定を決めるときに難易度(1〜5)が割り当てられます。倍率は敵データの値に掛けます。");
	{
		float difficultyTotal = 0.0f;
		for (const auto& d : config_.difficulties) { difficultyTotal += (std::max)(d.weight, 0.0f); }

		if (ImGui::BeginTable("difficulties", 9, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
			ImGui::TableSetupColumn("難易度");
			ImGui::TableSetupColumn("重み");
			ImGui::TableSetupColumn("確率");
			ImGui::TableSetupColumn("出現数(倍)");
			ImGui::TableSetupColumn("攻撃力(倍)");
			ImGui::TableSetupColumn("HP(倍)");
			ImGui::TableSetupColumn("お金(倍)");
			ImGui::TableSetupColumn("部屋");
			ImGui::TableSetupColumn("開始階層");
			ImGui::TableHeadersRow();

			for (int i = 0; i < int(config_.difficulties.size()); ++i) {
				DifficultyLevel& d = config_.difficulties[i];
				ImGui::PushID(i);
				ImGui::TableNextRow();

				ImGui::TableSetColumnIndex(0);
				const int level = i + kMinDifficulty;
				if (level == kBaseDifficulty) { ImGui::Text("%d(基準)", level); }
				else { ImGui::Text("%d", level); }

				ImGui::TableSetColumnIndex(1);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputFloat("##weight", &d.weight, 0.0f, 0.0f, "%.1f");
				d.weight = (std::max)(d.weight, 0.0f);

				ImGui::TableSetColumnIndex(2);
				if (difficultyTotal > 0.0f) { ImGui::Text("%.1f%%", d.weight / difficultyTotal * 100.0f); }
				else { ImGui::TextDisabled("-"); }

				ImGui::TableSetColumnIndex(3);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputFloat("##count", &d.enemyCountRate, 0.0f, 0.0f, "%.2f");
				d.enemyCountRate = (std::max)(d.enemyCountRate, 0.01f);

				ImGui::TableSetColumnIndex(4);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputFloat("##damage", &d.damageRate, 0.0f, 0.0f, "%.2f");
				d.damageRate = (std::max)(d.damageRate, 0.0f);

				ImGui::TableSetColumnIndex(5);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputFloat("##hp", &d.hpRate, 0.0f, 0.0f, "%.2f");
				d.hpRate = (std::max)(d.hpRate, 0.01f);

				ImGui::TableSetColumnIndex(6);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputFloat("##money", &d.moneyRate, 0.0f, 0.0f, "%.2f");
				d.moneyRate = (std::max)(d.moneyRate, 0.0f);

				ImGui::TableSetColumnIndex(7);
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::BeginCombo("##roomSize", RoomSizeLabel(d.roomSize))) {
					for (int s = 0; s < kRoomSizeCount; ++s) {
						const bool selected = (RoomSize(s) == d.roomSize);
						if (ImGui::Selectable(RoomSizeLabel(RoomSize(s)), selected)) { d.roomSize = RoomSize(s); }
						if (selected) { ImGui::SetItemDefaultFocus(); }
					}
					ImGui::EndCombo();
				}

				ImGui::TableSetColumnIndex(8);
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputInt("##minDepth", &d.minDepth, 0, 0);
				d.minDepth = (std::max)(d.minDepth, 1);

				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		Note("出現数: 上の「敵の基本の数」に掛けて四捨五入します(最低1)。");
		Note("部屋に置いた出現地点より敵が多いときは、足りない分を空いた床に自動で足します。");
		Note("お金: 敵が落とすお金と、部屋の報酬がお金のときの額に掛けて四捨五入します。");
		Note("部屋: 使う戦闘部屋の大きさです。どの部屋がどの大きさかは、下の「戦闘部屋の大きさ」で決めます。");
		Note("開始階層: この階層より前には選ばれません。確率は、全ての難易度が選べる階層での値です。");
	}

	DrawCombatRooms();

	// 報酬の確率
	ImGui::SeparatorText("報酬の確率");
	Note("部屋タイプごとの、クリア後チェストの中身です。数値は重みで、右の%は合計に対する割合です。");
	DrawReward("戦闘", RoomType::Combat);
	DrawReward("強敵", RoomType::Elite);
	DrawReward("ボス", RoomType::Boss);
}

void FloorEditor::DrawEnemyCounts() {
	ImGui::SeparatorText("敵の基本の数");
	Note("戦闘部屋に出る敵の数です。開始階層から、次の行の開始階層の前まで使います。強敵とボスの部屋は常に1です。");

	constexpr int kInputColumns = 2; // 開始階層・基本の数
	const int columnCount = kInputColumns + int(config_.difficulties.size()) + 1; // 最後は削除ボタン
	int removeIndex = -1;
	if (ImGui::BeginTable("enemyCounts", columnCount, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
		ImGui::TableSetupColumn("開始階層");
		ImGui::TableSetupColumn("基本の数");
		for (int i = 0; i < int(config_.difficulties.size()); ++i) {
			ImGui::TableSetupColumn(("難" + std::to_string(i + kMinDifficulty)).c_str());
		}
		ImGui::TableSetupColumn("");
		ImGui::TableHeadersRow();

		for (int row = 0; row < int(config_.enemyCounts.size()); ++row) {
			EnemyCountStep& step = config_.enemyCounts[row];
			ImGui::PushID(row);
			ImGui::TableNextRow();

			ImGui::TableSetColumnIndex(0);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputInt("##minDepth", &step.minDepth, 0, 0);
			step.minDepth = (std::max)(step.minDepth, 1);

			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputInt("##count", &step.count, 0, 0);
			step.count = std::clamp(step.count, 1, kMaxBaseEnemyCount);

			// 難易度の倍率を掛けた数(ゲームと同じ計算)
			for (int i = 0; i < int(config_.difficulties.size()); ++i) {
				ImGui::TableSetColumnIndex(kInputColumns + i);
				ImGui::Text("%d", config_.CombatEnemyCount(step.minDepth, i + kMinDifficulty));
			}

			ImGui::TableSetColumnIndex(columnCount - 1);
			ImGui::BeginDisabled(config_.enemyCounts.size() <= 1); // 1つは残す
			if (ImGui::Button("削除")) { removeIndex = row; }
			ImGui::EndDisabled();
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	if (removeIndex >= 0) { config_.enemyCounts.erase(config_.enemyCounts.begin() + removeIndex); }

	if (ImGui::Button("追加##enemyCount")) { AddEnemyCount(); }

	Note("難1〜難5: 基本の数に、下の難易度1〜5の倍率を掛けた後の数です。");
	Note("群れで出る敵は1つと数えるので、実際の数はこれより多くなることがあります。");
}

void FloorEditor::DrawEnemyMoney() {
	ImGui::SeparatorText("敵が落とすお金");
	ImGui::SetNextItemWidth(kEnemyMoneyInputWidth);
	ImGui::InputInt("基本の額(1体あたり)", &config_.enemyMoney);
	config_.enemyMoney = std::clamp(config_.enemyMoney, 0, kMaxEnemyMoney);

	// 難易度の倍率を掛けた額(ゲームと同じ計算)
	std::string amounts;
	for (int i = 0; i < int(config_.difficulties.size()); ++i) {
		if (i > 0) { amounts += " / "; }
		amounts += "難" + std::to_string(i + kMinDifficulty) + ": " + std::to_string(config_.EnemyMoney(config_.difficulties[i].moneyRate));
	}
	ImGui::TextUnformatted(amounts.c_str());
	Note("強敵とボスの部屋は基本の額のままです。召喚された敵は落としません。部屋の報酬のお金には影響しません。");
}

void FloorEditor::DrawShopPrices() {
	ImGui::SeparatorText("ショップの価格");
	Note("価格に、ばらつきの倍率をランダムに掛けたものが店の値段になります。次に入るショップから反映されます。");

	ShopPrices& prices = config_.shopPrices;
	struct Row { const char* label; int* price; };
	const Row rows[] = {
		{ "武器 Common", &prices.common },
		{ "武器 Rare", &prices.rare },
		{ "武器 Epic", &prices.epic },
		{ "武器 Legendary", &prices.legendary },
		{ "パッシブの3択", &prices.passiveChoice },
	};

	if (ImGui::BeginTable("shopPrices", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
		ImGui::TableSetupColumn("商品", ImGuiTableColumnFlags_WidthFixed, kShopItemColumnWidth);
		ImGui::TableSetupColumn("価格", ImGuiTableColumnFlags_WidthFixed, kShopPriceColumnWidth);
		ImGui::TableSetupColumn("店の値段");
		ImGui::TableHeadersRow();

		for (const Row& row : rows) {
			ImGui::PushID(row.label);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextUnformatted(row.label);

			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputInt("##price", row.price, 0, 0);
			*row.price = std::clamp(*row.price, 0, kMaxShopPrice);

			// ばらつきを掛けた範囲(ゲームと同じ計算)
			ImGui::TableSetColumnIndex(2);
			ImGui::Text("%d 〜 %d", ShopPrices::Apply(*row.price, prices.minRate), ShopPrices::Apply(*row.price, prices.maxRate));
			ImGui::PopID();
		}
		ImGui::EndTable();
	}

	ImGui::SetNextItemWidth(kShopRateInputWidth);
	ImGui::InputFloat("最小##shopRate", &prices.minRate, 0.0f, 0.0f, "%.2f");
	prices.minRate = std::clamp(prices.minRate, 0.0f, kMaxShopPriceRate);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(kShopRateInputWidth);
	ImGui::InputFloat("最大##shopRate", &prices.maxRate, 0.0f, 0.0f, "%.2f");
	prices.maxRate = std::clamp(prices.maxRate, 0.0f, kMaxShopPriceRate);
	ImGui::SameLine();
	ImGui::TextUnformatted("値段のばらつき(倍)");
	Note("最小と最大を両方1にすると、いつも価格どおりになります。");
}

void FloorEditor::DrawCombatRooms() {
	ImGui::SeparatorText("戦闘部屋の大きさ");
	Note("部屋ファイルごとに、大・中・小のどれで使うかを選びます。同じ大きさの部屋からは、同じ確率で選ばれます。");
	Note("部屋ファイル(combatRoom番号.json)を増やしたときは、「再読込」で一覧に出ます。");

	constexpr const char* kUnusedLabel = "使わない";
	if (ImGui::BeginTable("combatRooms", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
		ImGui::TableSetupColumn("部屋ファイル");
		ImGui::TableSetupColumn("大きさ", ImGuiTableColumnFlags_WidthFixed, 140.0f);
		ImGui::TableHeadersRow();

		// ファイルがなくても、設定に書かれている番号は出す(外せるように)
		std::set<int> numbers(combatRoomFiles_.begin(), combatRoomFiles_.end());
		for (const auto& rooms : config_.combatRooms) { numbers.insert(rooms.begin(), rooms.end()); }

		for (int number : numbers) {
			int current = -1; // 使わない
			for (int s = 0; s < kRoomSizeCount; ++s) {
				const auto& rooms = config_.combatRooms[s];
				if (std::find(rooms.begin(), rooms.end(), number) != rooms.end()) { current = s; break; }
			}

			ImGui::PushID(number);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("%s%d", RoomFilePrefix(RoomType::Combat), number);

			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::BeginCombo("##size", current >= 0 ? RoomSizeLabel(RoomSize(current)) : kUnusedLabel)) {
				for (int s = -1; s < kRoomSizeCount; ++s) {
					const bool selected = (s == current);
					if (ImGui::Selectable(s >= 0 ? RoomSizeLabel(RoomSize(s)) : kUnusedLabel, selected) && !selected) {
						for (auto& rooms : config_.combatRooms) { std::erase(rooms, number); }
						if (s >= 0) {
							// 番号順に入れる(ファイルの並びと同じ)
							auto& rooms = config_.combatRooms[s];
							rooms.insert(std::lower_bound(rooms.begin(), rooms.end(), number), number);
						}
					}
					if (selected) { ImGui::SetItemDefaultFocus(); }
				}
				ImGui::EndCombo();
			}
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
}

void FloorEditor::DrawReward(const char* title, RoomType type) {
	if (!ImGui::CollapsingHeader(title, ImGuiTreeNodeFlags_DefaultOpen)) { return; }
	ImGui::PushID(static_cast<int>(type));

	RewardRate& r = config_.RewardOf(type);

	ImGui::TextDisabled("報酬の種類");
	const float kindTotal = (std::max)(r.money, 0.0f) + (std::max)(r.weapon, 0.0f) + (std::max)(r.passive, 0.0f) + (std::max)(r.heal, 0.0f);
	WeightRow("お金", r.money, kindTotal);
	WeightRow("武器", r.weapon, kindTotal);
	WeightRow("パッシブ", r.passive, kindTotal);
	WeightRow("回復", r.heal, kindTotal);

	ImGui::TextDisabled("武器のレアリティ");
	ImGui::BeginDisabled(r.weapon <= 0.0f);
	const float rarityTotal = (std::max)(r.common, 0.0f) + (std::max)(r.rare, 0.0f) + (std::max)(r.epic, 0.0f) + (std::max)(r.legendary, 0.0f);
	WeightRow("Common", r.common, rarityTotal);
	WeightRow("Rare", r.rare, rarityTotal);
	WeightRow("Epic", r.epic, rarityTotal);
	WeightRow("Legendary", r.legendary, rarityTotal);
	ImGui::EndDisabled();
	if (r.weapon <= 0.0f) { ImGui::TextDisabled("(武器の重みが0のため使われません)"); }

	ImGui::BeginDisabled(r.money <= 0.0f);
	ImGui::SetNextItemWidth(110.0f);
	ImGui::InputInt("お金の額", &r.moneyAmount, 0, 0);
	r.moneyAmount = (std::max)(r.moneyAmount, 0);
	ImGui::EndDisabled();

	ImGui::PopID();
}

void FloorEditor::DrawPopups() {
	if (openRegeneratePopup_) { ImGui::OpenPopup("フロアを作り直す"); openRegeneratePopup_ = false; }

	if (EditorUtil::ReloadConfirmPopup(openReloadPopup_)) { Load(); }

	if (ImGui::BeginPopupModal("フロアを作り直す", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		const bool dirty = history_.dirty;
		ImGui::TextUnformatted("現在の進行を捨てて、最初の部屋から新しいフロアを作ります。");
		if (dirty) { ImGui::TextColored(kWarnColor, "未保存の変更があります。保存してから作り直します。"); }

		ImGui::BeginDisabled(dirty && hasError_);
		if (ImGui::Button(dirty ? "保存して作り直す" : "作り直す")) {
			if (!dirty || Save()) {
				if (onRegenerate_) { onRegenerate_(); }
			}
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("キャンセル")) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}
}

#else

void FloorEditor::Draw() {}

#endif
