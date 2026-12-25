#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include <Externals/nlohmann/json.hpp>
#include "Engine/Math/MathUtils.h"

/// <summary>
/// 調整値の登録・保存(Resources/Data/Tuning/<グループ名>.json)
/// グループ名を "Status/Burn" のように / で区切ると、ファイルもフォルダに分かれる
/// 登録した変数は、JSON に値があればその値で上書きされ、ImGui の「Tuning」ウィンドウで編集・保存できる
/// </summary>
/// 使い方:
///   TuningParams::Get().SetGroupLabel("Player", "プレイヤー");
///   TuningParams::Get().Bind("Player", "moveSpeed", "移動の速さ", &moveSpeed);
///   (key は JSON のキー、label は ImGui に出す日本語名。label は変えても保存した値に影響しない)
///   (登録時の変数の値が既定値。JSON にキーがなければ既定値のまま)
/// ※ 渡す変数は、プログラム終了まで残る場所(static な設定構造体のメンバなど)にする。
///    敵や弾など、生成・破棄されるオブジェクトのメンバを登録しない。
class TuningParams {
public:
	static TuningParams& Get();

	// グループの日本語名(ImGui の見出し)
	void SetGroupLabel(const std::string& group, const std::string& label);

	void Bind(const std::string& group, const std::string& key, const std::string& label, float* value, float dragSpeed = 0.01f);
	void Bind(const std::string& group, const std::string& key, const std::string& label, int* value);
	void Bind(const std::string& group, const std::string& key, const std::string& label, bool* value);
	void Bind(const std::string& group, const std::string& key, const std::string& label, Vector3* value, float dragSpeed = 0.01f);

	// グループの値をファイルに保存する(成功したら true)
	bool Save(const std::string& group);
	// グループの値をファイルから読み直す(ImGui で触った値を元に戻す)
	void Reload(const std::string& group);

	// 編集ウィンドウ(USE_IMGUI のときだけ表示)
	void DrawImGui();

private:
	TuningParams() = default;

	enum class Type { Float, Int, Bool, Vector3 };
	struct Item {
		std::string key;
		std::string label;	// ImGui に出す名前
		Type type;
		void* value;
		float dragSpeed;
	};
	struct Group {
		std::string label;				// ImGui の見出しに出す名前(空ならグループ名だけ)
		std::vector<Item> items;		// 登録順(保存もこの順)
		nlohmann::ordered_json file;	// ファイルの内容(登録されていないキーも保存時に残す)
		bool isLoaded = false;
		bool isDirty = false;			// 保存していない変更がある
	};

	Group& GetGroup(const std::string& name);
	void AddItem(const std::string& group, Item item);
	static void ApplyFromJson(const Item& item, const nlohmann::ordered_json& json);
	static nlohmann::ordered_json ToJson(const Item& item);
	static std::filesystem::path FilePath(const std::string& group);

	std::map<std::string, Group> groups_;
};
