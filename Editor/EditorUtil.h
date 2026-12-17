#pragma once
#ifdef USE_IMGUI
#include <algorithm>
#include <optional>
#include <string>
#include <vector>
#include "imgui.h"
#include "Data/DataIssue.h"

/// <summary>
/// エディタ共通のImGui部品
/// </summary>
namespace EditorUtil {

	// ---- 色 ----
	inline const ImVec4 kErrorColor(1.0f, 0.4f, 0.4f, 1.0f);
	inline const ImVec4 kWarnColor(1.0f, 0.85f, 0.3f, 1.0f);

	// ---- 表記(エディタ間でそろえる) ----
	inline constexpr const char* kReloadLabel = "再読込";
	inline constexpr const char* kReloadPopupId = "再読込の確認";
	inline constexpr const char* kCancelLabel = "キャンセル";
	inline constexpr const char* kDirtyText = "(未保存)";

	// ================================================================
	// ウィンドウ
	// ================================================================

	/// <summary>
	/// エディタのウィンドウ(Begin / End の組を自動で閉じる)
	/// </summary>
	class Window {
	public:
		explicit Window(const char* title, const ImVec2& initialSize = ImVec2(0.0f, 0.0f)) {
			if (initialSize.x > 0.0f && initialSize.y > 0.0f) {
				ImGui::SetNextWindowSize(initialSize, ImGuiCond_FirstUseEver);
			}
			isOpen_ = ImGui::Begin(title);
		}
		~Window() { ImGui::End(); }

		Window(const Window&) = delete;
		Window& operator=(const Window&) = delete;

		explicit operator bool() const { return isOpen_; }

	private:
		bool isOpen_ = false;
	};

	// ================================================================
	// ファイルの状態
	// ================================================================

	// 未保存の印(直前の項目の横に出す)
	inline void DirtyMark(bool dirty) {
		if (!dirty) { return; }
		ImGui::SameLine();
		ImGui::TextColored(kWarnColor, "%s", kDirtyText);
	}

	// 編集中のファイルのパスと、未保存の印
	inline void FileHeader(const std::string& path, bool dirty) {
		ImGui::TextDisabled("%s", path.c_str());
		DirtyMark(dirty);
	}

	// 一覧の項目名(変更ありは * を付ける。### から後ろだけがIDになるので、* が付いても選択が外れない)
	inline std::string DirtyLabel(const std::string& key, bool dirty) {
		return key + (dirty ? " *" : "") + "###" + key;
	}

	// 直前の操作結果
	inline void Status(const std::string& status) {
		if (!status.empty()) { ImGui::TextDisabled("%s", status.c_str()); }
	}

	// ================================================================
	// 保存・再読込
	// ================================================================

	// 保存ボタン(エラーがあるときは押せない)。押されたら true
	inline bool SaveButton(const char* label, bool hasError) {
		ImGui::BeginDisabled(hasError);
		const bool pressed = ImGui::Button(label);
		ImGui::EndDisabled();
		if (hasError && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
			ImGui::SetTooltip("エラーを直すと保存できます");
		}
		return pressed;
	}

	/// <summary>
	/// 再読込ボタン。未保存の変更がなければ true(すぐ読み直す)
	/// 未保存の変更があれば openConfirm を立てて、ReloadConfirmPopup で確認する
	/// (ボタンが子ウィンドウの中にあってもよいように、ポップアップはフラグで開く)
	/// </summary>
	inline bool ReloadButton(bool dirty, bool& openConfirm) {
		if (!ImGui::Button(kReloadLabel)) { return false; }
		if (dirty) {
			openConfirm = true;
			return false;
		}
		return true;
	}

	// 再読込の確認(エディタのウィンドウ直下で毎フレーム呼ぶ)。「再読込する」が押されたら true
	inline bool ReloadConfirmPopup(bool& openConfirm) {
		if (openConfirm) {
			ImGui::OpenPopup(kReloadPopupId);
			openConfirm = false;
		}

		bool confirmed = false;
		if (ImGui::BeginPopupModal(kReloadPopupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			ImGui::TextUnformatted("保存していない変更は破棄されます。");
			if (ImGui::Button("再読込する")) {
				confirmed = true;
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button(kCancelLabel)) { ImGui::CloseCurrentPopup(); }
			ImGui::EndPopup();
		}
		return confirmed;
	}

	// ================================================================
	// 検証結果
	// ================================================================

	// エラー(保存できない問題)があるか
	inline bool HasError(const std::vector<DataIssue>& issues) {
		return std::any_of(issues.begin(), issues.end(), [](const DataIssue& i) { return i.isError; });
	}

	// 検証結果を表示する。エラーがあれば true
	inline bool DrawIssues(const std::vector<DataIssue>& issues) {
		ImGui::PushTextWrapPos(0.0f);
		for (const auto& issue : issues) {
			if (issue.isError) {
				ImGui::TextColored(kErrorColor, "[エラー] %s", issue.message.c_str());
			} else {
				ImGui::TextColored(kWarnColor, "[警告] %s", issue.message.c_str());
			}
		}
		ImGui::PopTextWrapPos();
		return HasError(issues);
	}

	// ================================================================
	// 入力
	// ================================================================

	// 有効/無効を切り替えられる項目(チェックボックスで出し入れ)
	template <typename T, typename Body>
	void Section(const char* label, std::optional<T>& value, const T& defaultValue, Body body) {
		bool enabled = value.has_value();
		if (ImGui::Checkbox(label, &enabled)) {
			if (enabled) { value = defaultValue; } else { value.reset(); }
		}
		if (value) {
			ImGui::Indent();
			ImGui::PushID(label);
			body(*value);
			ImGui::PopID();
			ImGui::Unindent();
		}
	}

	// 範囲を守る DragFloat
	inline bool DragFloat(const char* label, float* v, float speed, float min, float max, const char* format = "%.2f") {
		return ImGui::DragFloat(label, v, speed, min, max, format, ImGuiSliderFlags_AlwaysClamp);
	}

	inline bool DragInt(const char* label, int* v, float speed, int min, int max) {
		return ImGui::DragInt(label, v, speed, min, max, "%d", ImGuiSliderFlags_AlwaysClamp);
	}

	// 重みの入力1行(0未満にはしない)。total が正なら、合計に対する割合を横に出す。変更したら true
	inline bool WeightRow(const char* label, float& value, float total, const char* format = "%.1f", float width = 110.0f) {
		ImGui::SetNextItemWidth(width);
		const bool changed = ImGui::InputFloat(label, &value, 0.0f, 0.0f, format);
		if (value < 0.0f) { value = 0.0f; }
		if (total > 0.0f) {
			ImGui::SameLine();
			ImGui::Text("(%.1f%%)", value / total * 100.0f);
		}
		return changed;
	}

	// 説明(薄文字・折り返し)
	inline void Note(const char* text) {
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextDisabled("%s", text);
		ImGui::PopTextWrapPos();
	}
}
#endif
