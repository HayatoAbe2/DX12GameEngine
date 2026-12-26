#pragma once
#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "Editor/EditHistory.h"
#include "Editor/EditorFile.h"

/// <summary>
/// 1つのJSONファイルに「名前: 内容」で並ぶデータの、編集中の一覧(読み込み・保存・追加・削除・名前変更・履歴)
/// </summary>
template <class Data>
class JsonEntryList {
public:
	struct Entry {
		std::string key;		// 名前(jsonのキー)
		Data data;				// 編集中の内容
		EditHistory history;
		bool isNew = false;		// まだファイルに無い

		bool IsDirty() const { return history.dirty || isNew; }
	};

	using Reader = std::function<Data(const std::string&, const nlohmann::json&)>;
	using Writer = std::function<nlohmann::ordered_json(const Data&)>;

	JsonEntryList(std::string path, Reader reader, Writer writer)
		: path_(std::move(path)), reader_(std::move(reader)), writer_(std::move(writer)) {}

	// ---- 一覧 ----
	std::vector<Entry>& Entries() { return entries_; }
	const std::vector<Entry>& Entries() const { return entries_; }
	const std::string& GetPath() const { return path_; }

	Entry* Selected() { return selected_ >= 0 && selected_ < int(entries_.size()) ? &entries_[selected_] : nullptr; }
	int GetSelectedIndex() const { return selected_; }
	void Select(int index) { selected_ = index; }
	void Select(const std::string& key) {
		const auto it = FindIterator(key);
		selected_ = it == entries_.end() ? -1 : int(it - entries_.begin());
	}

	Entry* Find(const std::string& key) {
		const auto it = FindIterator(key);
		return it == entries_.end() ? nullptr : &*it;
	}

	bool AnyDirty() const {
		return std::any_of(entries_.begin(), entries_.end(), [](const Entry& e) { return e.IsDirty(); });
	}

	// 新しい名前の確認(問題がなければ空文字)
	std::string CheckNewKey(const std::string& key) const {
		if (key.empty()) { return "名前を入力してください"; }
		const bool isValid = std::all_of(key.begin(), key.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; });
		if (!isValid) { return "名前には英数字と _ だけが使えます"; }
		const bool exists = std::any_of(entries_.begin(), entries_.end(), [&key](const Entry& e) { return e.key == key; });
		return exists ? "同じ名前があります" : std::string();
	}

	// ---- ファイル(失敗したら false。理由は GetError) ----
	const std::string& GetError() const { return error_; }

	// 読み込み直す(保存していない変更は消える)
	bool Load() {
		nlohmann::ordered_json root;
		const std::string selectedKey = Selected() ? Selected()->key : std::string();
		if (!Read(root)) { return false; }

		entries_.clear();
		for (const auto& [key, value] : root.items()) {
			if (!value.is_object()) { continue; }
			Entry entry{ key, reader_(key, nlohmann::json(value)) };
			entry.history.Reset(Snapshot(entry.data));
			entries_.push_back(std::move(entry));
		}
		Select(selectedKey);
		return true;
	}

	// 1つだけ書き換える(ほかの項目はファイルの内容のまま。新規は末尾に追加)
	bool Save(Entry& entry) {
		entry.history.Commit(Snapshot(entry.data));
		nlohmann::ordered_json root;
		if (!Read(root)) { return false; }
		root[entry.key] = writer_(entry.data);
		if (!Write(root)) { return false; }
		entry.isNew = false;
		entry.history.MarkSaved();
		return true;
	}

	bool DeleteSelected() {
		Entry* entry = Selected();
		if (!entry) { return false; }
		if (!entry->isNew) {
			nlohmann::ordered_json root;
			if (!Read(root)) { return false; }
			root.erase(entry->key);
			if (!Write(root)) { return false; }
		}
		entries_.erase(entries_.begin() + selected_);
		selected_ = -1;
		return true;
	}

	// 選択中の名前を変える(並びはそのまま。保存していない変更は、未保存のまま残る)
	bool RenameSelected(const std::string& newKey) {
		Entry* entry = Selected();
		if (!entry) { return false; }
		if (!entry->isNew) {
			nlohmann::ordered_json root;
			if (!Read(root)) { return false; }
			nlohmann::ordered_json renamed = nlohmann::ordered_json::object();
			for (const auto& [key, value] : root.items()) { renamed[key == entry->key ? newKey : key] = value; }
			if (!Write(renamed)) { return false; }
		}
		entry->key = newKey;
		return true;
	}

	// ---- 編集 ----
	// 追加して選択する(保存するまでファイルには無い)
	void Add(const std::string& key, Data data) {
		Entry entry{ key, std::move(data) };
		entry.history.Reset(Snapshot(entry.data));
		entry.isNew = true;
		entries_.push_back(std::move(entry));
		selected_ = int(entries_.size()) - 1;
	}

	void DuplicateSelected() {
		const Entry* source = Selected();
		if (!source) { return; }
		std::string key = source->key + "_Copy";
		for (int n = 2; !CheckNewKey(key).empty(); ++n) { key = source->key + "_Copy" + std::to_string(n); }
		Add(key, Data(source->data));
	}

	// 操作が終わったタイミングで履歴に積む
	void Commit(Entry& entry) { entry.history.Commit(Snapshot(entry.data)); }
	void Undo(Entry& entry) { if (auto s = entry.history.Undo()) { entry.data = Restore(entry.key, *s); } }
	void Redo(Entry& entry) { if (auto s = entry.history.Redo()) { entry.data = Restore(entry.key, *s); } }

	// すべての項目の内容を、履歴ごと書き換える(参照している名前が変わったとき用)
	void TransformAll(const std::function<void(Data&)>& change) {
		for (Entry& entry : entries_) {
			change(entry.data);
			entry.history.Transform([&](const std::string& snapshot) {
				Data data = Restore(entry.key, snapshot);
				change(data);
				return Snapshot(data);
				});
		}
	}

	// 保存済みの内容(ファイルに無ければ空の内容)
	Data SavedData(const Entry& entry) const {
		return entry.isNew ? reader_(entry.key, nlohmann::json::object()) : Restore(entry.key, entry.history.saved);
	}

private:
	auto FindIterator(const std::string& key) {
		return std::find_if(entries_.begin(), entries_.end(), [&key](const Entry& e) { return e.key == key; });
	}

	std::string Snapshot(const Data& data) const { return writer_(data).dump(); }
	Data Restore(const std::string& key, const std::string& snapshot) const { return reader_(key, nlohmann::json::parse(snapshot)); }

	bool Read(nlohmann::ordered_json& root) {
		if (EditorFile::ReadJson(path_, root) && root.is_object()) { return true; }
		error_ = "ファイルを読めません: " + path_;
		return false;
	}
	bool Write(const nlohmann::ordered_json& root) {
		if (EditorFile::WriteJson(path_, root)) { return true; }
		error_ = "ファイルに書き込めません: " + path_;
		return false;
	}

	std::string path_;
	Reader reader_;
	Writer writer_;
	std::vector<Entry> entries_;	// ファイルの並びのまま
	int selected_ = -1;
	std::string error_;
};
