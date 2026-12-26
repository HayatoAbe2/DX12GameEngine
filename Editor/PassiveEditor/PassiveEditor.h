#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "Objects/Item/Passive/PassiveData.h"
#include "Editor/EditHistory.h"

class Texture;

/// <summary>
/// パッシブエディタ(ImGui)。Resources/Data/Passives/Passives.json を編集して保存する
/// 「いつも働く効果」と「条件 + 効果」を並べて、アイテムを作る
/// </summary>
class PassiveEditor {
public:
	PassiveEditor();

	// アイコン画像を読み込む(描画の途中では読み込めないので、シーンの更新で呼ぶ)
	void Update();
	void Draw();

	// 保存・削除した後に呼ばれる(ゲームのデータの再読み込み用)
	void SetOnApplied(std::function<void()> onApplied) { onApplied_ = std::move(onApplied); }
	// 「出す」ボタンが押されたときに呼ばれる(引数は識別名)。設定するとボタンが出る
	void SetOnSpawn(std::function<void(const std::string&)> onSpawn) { onSpawn_ = std::move(onSpawn); }

	// タグ(識別名)を付けているパッシブの表示名
	std::vector<std::string> FindTagUsers(const std::string& tagKey) const;
	// タグの識別名の変更を、編集中の内容に反映する(ファイルは書き換え済み)
	void ReplaceTags(const ItemTagChanges& changes);

private:
	// 編集対象1つ分
	struct Entry {
		PassiveData data;
		EditHistory history;
		bool isNew = false;   // まだファイルに無い
	};

	void Scan();
	Entry* Selected();

	void DrawList();
	void DrawEditor(Entry& entry);
	void DrawBasic(PassiveData& data);
	void DrawImageSelect(PassiveData& data);
	void DrawDescription(PassiveData& data);
	void DrawAlways(PassiveData& data);
	void DrawRules(PassiveData& data);
	void DrawPopups();

	void AddNew(const std::string& key);
	void Duplicate();
	void DeleteSelected();
	bool Rename(const std::string& newKey);
	bool Save(Entry& entry);
	void Undo(Entry& entry);
	void Redo(Entry& entry);
	void ApplySnapshot(Entry& entry, const std::string& snapshot);

	std::string CheckNewKey(const std::string& key) const;
	static std::string Snapshot(const PassiveData& data);

	std::vector<Entry> entries_;   // ファイルの並びのまま(並び順は抽選の番号)
	int selected_ = -1;

	std::vector<std::string> images_;	// 選べる画像のファイル名
	std::map<std::string, std::shared_ptr<Texture>> textures_;	// 画像のファイル名 → 読み込んだ画像

	std::string newName_;
	std::string renameName_;
	bool openNewPopup_ = false;
	bool openDeletePopup_ = false;
	bool openRenamePopup_ = false;
	bool openReloadPopup_ = false;

	std::string status_;
	std::function<void()> onApplied_;
	std::function<void(const std::string&)> onSpawn_;
};
