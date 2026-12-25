#include "TuningParams.h"
#include "Data/JsonFormat.h"
#include "Engine/Graphics/Debug/ImGuiManager/ImGuiManager.h"
#include <format>
#include <fstream>
#include <string>

namespace {
	const std::filesystem::path kTuningDirectory = "Resources/Data/Tuning";

#ifdef USE_IMGUI
	constexpr float kValueWidthRate = 0.4f;	// 値の欄の幅(ウィンドウの幅に対する割合。残りに日本語名を出す)
#endif

	// float をそのまま double にすると 0.32 が 0.3199999928... になるので、短い表記を経由する
	double ToCleanDouble(float value) {
		return std::stod(std::format("{}", value));
	}
}

TuningParams& TuningParams::Get() {
	static TuningParams instance;
	return instance;
}

std::filesystem::path TuningParams::FilePath(const std::string& group) {
	return kTuningDirectory / (group + ".json");
}

TuningParams::Group& TuningParams::GetGroup(const std::string& name) {
	Group& group = groups_[name];
	if (!group.isLoaded) {
		group.isLoaded = true;
		std::ifstream file(FilePath(name));
		if (file) {
			// 壊れたファイルは無視して既定値で動かす
			group.file = nlohmann::ordered_json::parse(file, nullptr, false);
			if (group.file.is_discarded() || !group.file.is_object()) {
				group.file = nlohmann::ordered_json::object();
			}
		} else {
			group.file = nlohmann::ordered_json::object();
		}
	}
	return group;
}

void TuningParams::AddItem(const std::string& groupName, Item item) {
	Group& group = GetGroup(groupName);

	// ファイルに値があれば読み込む
	if (auto it = group.file.find(item.key); it != group.file.end()) {
		ApplyFromJson(item, *it);
	}

	// 同じキーをもう一度登録したら、場所を差し替える
	for (Item& existing : group.items) {
		if (existing.key == item.key) {
			existing = item;
			return;
		}
	}
	group.items.push_back(item);
}

void TuningParams::SetGroupLabel(const std::string& group, const std::string& label) {
	GetGroup(group).label = label;
}

void TuningParams::Bind(const std::string& group, const std::string& key, const std::string& label, float* value, float dragSpeed) {
	AddItem(group, { key, label, Type::Float, value, dragSpeed });
}
void TuningParams::Bind(const std::string& group, const std::string& key, const std::string& label, int* value) {
	AddItem(group, { key, label, Type::Int, value, 1.0f });
}
void TuningParams::Bind(const std::string& group, const std::string& key, const std::string& label, bool* value) {
	AddItem(group, { key, label, Type::Bool, value, 0.0f });
}
void TuningParams::Bind(const std::string& group, const std::string& key, const std::string& label, Vector3* value, float dragSpeed) {
	AddItem(group, { key, label, Type::Vector3, value, dragSpeed });
}

void TuningParams::ApplyFromJson(const Item& item, const nlohmann::ordered_json& json) {
	// 型が合わない値は無視する(既定値のまま)
	switch (item.type) {
	case Type::Float:
		if (json.is_number()) { *static_cast<float*>(item.value) = json.get<float>(); }
		break;
	case Type::Int:
		if (json.is_number()) { *static_cast<int*>(item.value) = json.get<int>(); }
		break;
	case Type::Bool:
		if (json.is_boolean()) { *static_cast<bool*>(item.value) = json.get<bool>(); }
		break;
	case Type::Vector3:
		if (json.is_array() && json.size() == 3 && json[0].is_number() && json[1].is_number() && json[2].is_number()) {
			*static_cast<Vector3*>(item.value) = { json[0].get<float>(), json[1].get<float>(), json[2].get<float>() };
		}
		break;
	}
}

nlohmann::ordered_json TuningParams::ToJson(const Item& item) {
	switch (item.type) {
	case Type::Float:	return ToCleanDouble(*static_cast<const float*>(item.value));
	case Type::Int:		return *static_cast<const int*>(item.value);
	case Type::Bool:	return *static_cast<const bool*>(item.value);
	case Type::Vector3: {
		const Vector3& v = *static_cast<const Vector3*>(item.value);
		return nlohmann::ordered_json::array({ ToCleanDouble(v.x), ToCleanDouble(v.y), ToCleanDouble(v.z) });
	}
	}
	return nullptr;
}

bool TuningParams::Save(const std::string& groupName) {
	Group& group = GetGroup(groupName);

	// 登録順に書き出し、ファイルにだけあるキー(今は使っていない値)は後ろに残す
	nlohmann::ordered_json json = nlohmann::ordered_json::object();
	for (const Item& item : group.items) {
		json[item.key] = ToJson(item);
	}
	for (auto it = group.file.begin(); it != group.file.end(); ++it) {
		if (!json.contains(it.key())) { json[it.key()] = it.value(); }
	}

	std::error_code ec;
	std::filesystem::create_directories(FilePath(groupName).parent_path(), ec);
	std::ofstream file(FilePath(groupName));
	if (!file) { return false; }
	file << DumpJson(json);
	if (!file) { return false; }

	group.file = json;
	group.isDirty = false;
	return true;
}

void TuningParams::Reload(const std::string& groupName) {
	Group& group = groups_[groupName];
	group.isLoaded = false;
	GetGroup(groupName);
	for (const Item& item : group.items) {
		if (auto it = group.file.find(item.key); it != group.file.end()) {
			ApplyFromJson(item, *it);
		}
	}
	group.isDirty = false;
}

void TuningParams::DrawImGui() {
#ifdef USE_IMGUI
	ImGui::Begin("Tuning");
	for (auto& [name, group] : groups_) {
		// 見出しは「日本語名 (グループ名)」。グループ名は JSON のファイル名と同じ
		const std::string title = group.label.empty() ? name : group.label + " (" + name + ")";
		const std::string header = title + (group.isDirty ? " *###" : "###") + name;
		if (!ImGui::CollapsingHeader(header.c_str())) { continue; }

		ImGui::PushID(name.c_str());
		ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * kValueWidthRate);
		for (const Item& item : group.items) {
			// 日本語名を出し、ImGui の中での区別には key を使う
			const std::string label = item.label + "###" + item.key;
			bool changed = false;
			switch (item.type) {
			case Type::Float:
				changed = ImGui::DragFloat(label.c_str(), static_cast<float*>(item.value), item.dragSpeed);
				break;
			case Type::Int:
				changed = ImGui::DragInt(label.c_str(), static_cast<int*>(item.value));
				break;
			case Type::Bool:
				changed = ImGui::Checkbox(label.c_str(), static_cast<bool*>(item.value));
				break;
			case Type::Vector3:
				changed = ImGui::DragFloat3(label.c_str(), &static_cast<Vector3*>(item.value)->x, item.dragSpeed);
				break;
			}
			// マウスを乗せると JSON のキーを出す
			if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%s", item.key.c_str()); }
			group.isDirty = group.isDirty || changed;
		}
		ImGui::PopItemWidth();

		if (ImGui::Button("保存")) {
			Save(name);
		}
		ImGui::SameLine();
		if (ImGui::Button("ファイルから読み直す")) {
			Reload(name);
		}
		if (group.isDirty) {
			ImGui::SameLine();
			ImGui::TextDisabled("(未保存)");
		}
		ImGui::PopID();
	}
	ImGui::End();
#endif
}
