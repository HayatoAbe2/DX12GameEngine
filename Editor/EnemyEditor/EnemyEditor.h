#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "Objects/Character/Enemy/EnemyData.h"
#include "Editor/EditHistory.h"

/// <summary>
/// 敵エディタ(ImGui)。Resources/Data/Enemies/Enemies.json を編集して保存する
/// </summary>
class EnemyEditor {
public:
	EnemyEditor();

	void Draw();

	// 保存・削除した後に呼ばれる(ゲームの敵データの再読み込み用)
	void SetOnApplied(std::function<void()> onApplied) { onApplied_ = std::move(onApplied); }

	// 敵の名前を変えた後に呼ばれる(引数は前の名前と新しい名前。参照元のファイルも書き換えたときだけ)
	void SetOnEnemyRenamed(std::function<void(const std::string&, const std::string&)> onRenamed) { onEnemyRenamed_ = std::move(onRenamed); }

	// 攻撃の名前が変わったので、編集中の内容も合わせる(ファイルは書き換え済み)
	void RenameAttack(const std::string& oldName, const std::string& newName);

	// 「出す」ボタンが押されたときに呼ばれる(引数は敵の名前と、残りHPの割合)。設定するとボタンが出る
	void SetOnSpawn(std::function<void(const std::string&, float)> onSpawn) { onSpawn_ = std::move(onSpawn); }

private:
	// 編集対象1つ分(1つのキー = 1種類の敵)
	struct Entry {
		std::string key;      // 敵の名前(jsonのキー)
		EnemyData data;
		EditHistory history;
		bool isNew = false;   // まだファイルに無い
	};

	void Scan();
	Entry* Selected();

	void DrawList();
	void DrawEditor(Entry& entry);
	// 攻撃の段階(HPが減ると次へ進む)
	void DrawAttackPhases(Entry& entry, bool hasError);
	// 敵を出すボタン(未保存なら保存してから出す)。hpRate: 出てきたときの残りHPの割合
	void DrawSpawnButton(Entry& entry, const char* label, float hpRate, bool hasError);
	void DrawPopups();

	void AddNew(const std::string& key);
	void Duplicate();
	void DeleteSelected();
	// 選択中の敵の名前を変える。updateRefs: 出現率のファイルも書き換える
	bool Rename(const std::string& newKey, bool updateRefs);
	bool Save(Entry& entry);
	void Undo(Entry& entry);
	void Redo(Entry& entry);
	void ApplySnapshot(Entry& entry, const std::string& snapshot);

	std::string CheckNewKey(const std::string& key) const;
	static std::string Snapshot(const EnemyData& data);

	std::vector<Entry> entries_;   // ファイルの並びのまま
	int selected_ = -1;
	std::vector<std::string> models_;

	// モデルごとのアニメーション名(モデルファイルから読む。再読込でクリア)
	std::map<std::string, std::vector<std::string>> animationNames_;
	const std::vector<std::string>& AnimationNames(const std::string& modelName);
	// モデルごとのアニメーションの元の長さ(秒。分からないものは-1)
	std::map<std::string, std::vector<float>> animationDurations_;
	const std::vector<float>& AnimationDurations(const std::string& modelName);

	std::string newName_;
	bool openNewPopup_ = false;
	bool openDeletePopup_ = false;
	bool openRenamePopup_ = false;
	std::string renameName_;
	bool renameUpdateRefs_ = true;
	bool openReloadPopup_ = false;

	std::string status_;
	std::function<void()> onApplied_;
	std::function<void(const std::string&, const std::string&)> onEnemyRenamed_;
	std::function<void(const std::string&, float)> onSpawn_;
};
