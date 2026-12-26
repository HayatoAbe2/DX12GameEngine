#pragma once
#include <functional>
#include <string>
#include <vector>
#include "Data/DataIssue.h"
#include "Objects/Item/ItemTag.h"

/// <summary>
/// タグエディタ(ImGui)。武器とパッシブに付けるタグの種類(Resources/Data/Tags/ItemTags.json)を編集する
/// 保存すると、識別名の変更と削除を、付けてある武器とパッシブのファイルにも反映する
/// </summary>
class ItemTagEditor {
public:
	ItemTagEditor();

	void Draw();

	// タグ(識別名)を付けている武器・パッシブの表示名を調べる関数
	void SetFindUsers(std::function<std::vector<std::string>(const std::string&)> findUsers) { findUsers_ = std::move(findUsers); }
	// 保存した後に呼ばれる(引数は識別名の変更。ほかのエディタとゲームへの反映用)
	void SetOnSaved(std::function<void(const ItemTagChanges&)> onSaved) { onSaved_ = std::move(onSaved); }

private:
	// 編集中のタグ1つ分
	struct Row {
		int id = 0;				// ImGui用の番号(並べ替えても変わらない)
		std::string savedKey;	// 保存済みの識別名(新しいタグは空)
		ItemTagData data;
	};

	void Reload();
	void Save();

	bool IsDirty() const;
	std::vector<DataIssue> Validate() const;
	// 保存すると起こる、識別名の変更と削除
	ItemTagChanges MakeChanges() const;
	std::vector<std::string> FindUsers(const std::string& key) const;

	void DrawTable();
	void DrawRemovedTags() const;

	std::vector<Row> rows_;
	std::vector<ItemTagData> saved_;	// 保存済みの内容
	int nextId_ = 0;
	bool isLoaded_ = false;				// ファイルを読めたか(読めないときは、上書きしないよう保存させない)
	bool openReloadPopup_ = false;
	std::string status_;

	std::function<std::vector<std::string>(const std::string&)> findUsers_;
	std::function<void(const ItemTagChanges&)> onSaved_;
};
