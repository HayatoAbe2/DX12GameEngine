#include "SceneEditor.h"
#include <cmath>

#ifdef USE_IMGUI
namespace {
	// タイル単位で置く物(今の部屋データと同じモデル・高さ・大きさ)
	struct TilePreset {
		const char* label;
		const char* tag;
		const char* directory;
		const char* file;
		float y;		// 中心の高さ
		ImU32 color;	// 枠の色
	};
	constexpr TilePreset kTilePresets[] = {
		{ "床",     "floor",   "Resources/Models/Floor",   "floor.obj",     -0.75f, IM_COL32(80, 220, 120, 255) },
		{ "壁",     "wall",    "Resources/Models/block",   "block.obj",      0.75f, IM_COL32(240, 200, 80, 255) },
		{ "バリア", "barrier", "Resources/Debug/whiteCube", "whiteCube.obj", 0.75f, IM_COL32(90, 140, 255, 255) },
	};
	constexpr int kTilePresetCount = int(std::size(kTilePresets));
	constexpr float kTileScale = 1.5f;			// 置くときの大きさ
	constexpr float kHiddenScale = 0.01f;		// これより小さいインスタンスは空き(置いていない)として扱う
	constexpr ImU32 kEraseColor = IM_COL32(255, 80, 80, 255);
	constexpr float kCursorThickness = 2.0f;

	// 出口(タグは FloorGenerator が探すもの。dx, dz は部屋の外へ向かう向き)
	struct ExitDirection {
		const char* label;
		const char* key;	// 出口のバリアの group
		const char* tag;
		int dx;
		int dz;
	};
	constexpr ExitDirection kExitDirections[] = {
		{ "北", "north", "northConnector",  0,  1 },
		{ "東", "east",  "eastConnector",   1,  0 },
		{ "南", "south", "southConnector",  0, -1 },
		{ "西", "west",  "westConnector",  -1,  0 },
	};
	constexpr int kExitDirectionCount = int(std::size(kExitDirections));
	constexpr int kTileToolExit = kTilePresetCount;		// 「出口」の道具の番号(床・壁・バリアの次)
	constexpr int kBarrierTool = 2;						// kTilePresets のバリア
	constexpr int kFloorTool = 0;						// kTilePresets の床
	constexpr int kWallTool = 1;						// kTilePresets の壁
	constexpr const char* kExitModelDirectory = "Resources/Debug/whiteCube";
	constexpr const char* kExitModelFile = "whiteCube.obj";
	constexpr int kExitHalfTiles = 1;					// 出口は中心から ±1 マス(3x3マス)
	constexpr float kExitHeightScale = 1.0f;			// 出口の高さ(今の部屋データと同じ)
	constexpr int kDoorwaySideOffset = kExitHalfTiles + 1;	// 壁の切れ目かどうかを、横に何マス離れたところの壁で見るか
	constexpr int kDoorwaySearchTiles = 8;				// 出口から内側へ、壁の切れ目を何マスまで探すか
	constexpr float kLinkDistance = 6.0f;				// 古いバリアを紐づける、出口からの距離(これより遠いものは紐づけない)
	constexpr ImU32 kExitColor = IM_COL32(255, 255, 255, 255);
	constexpr ImU32 kLinkedBarrierColor = IM_COL32(120, 170, 255, 200);
	constexpr float kLinkedBarrierThickness = 1.0f;

	int ToTileIndex(float position, float tileSize) {
		return int(std::floor(position / tileSize + 0.5f)); // MapTile と同じ丸め方
	}
}
#endif

void ToFloat16(float out[16], const Matrix4x4& m) {
	out[0] = m.m[0][0];
	out[1] = m.m[0][1];
	out[2] = m.m[0][2];
	out[3] = m.m[0][3];

	out[4] = m.m[1][0];
	out[5] = m.m[1][1];
	out[6] = m.m[1][2];
	out[7] = m.m[1][3];

	out[8] = m.m[2][0];
	out[9] = m.m[2][1];
	out[10] = m.m[2][2];
	out[11] = m.m[2][3];

	out[12] = m.m[3][0];
	out[13] = m.m[3][1];
	out[14] = m.m[3][2];
	out[15] = m.m[3][3];
}

SceneEditor::SceneEditor() {
	// 前回使用したファイル名を読み込む
	std::ifstream file("Resources/Debug/SceneEditor/Initialize/LastFile.json");

	if (file) {
		nlohmann::json json;
		file >> json;

		if (json.contains("fileName")) {
			currentFileName_ = json["fileName"];
		}
	}
}

void SceneEditor::Update() {
	if (scene_) {
		scene_->FlushDelete();
	}

#ifdef USE_IMGUI
	// タイルの配置中は、クリックで選択しない
	if (tileTool_ != kTileToolNone && scene_ && scene_->IsEditMode()) {
		UpdateTilePaint();
	} else if (!ImGuizmo::IsUsing() &&
		GameContext::GetInstance().Input().mouse.IsRelease(MouseButton::Left) &&
		scene_->IsEditMode()) {
		ClickSelect();
	} else if (scene_ && !scene_->IsEditMode()) {
		selected_ = nullptr;
	}

	if (undoRequest_) {
		auto snapshot = undoStack_.back();
		undoStack_.pop_back();
		DeserializeScene(snapshot);
		undoRequest_ = false;
	}
	if (redoRequest_) {
		auto snapshot = redoStack_.back();
		redoStack_.pop_back();
		DeserializeScene(snapshot);
		redoRequest_ = false;
	}
#endif
}

void SceneEditor::Draw(Camera* camera) {
#ifdef USE_IMGUI
	if (scene_) {
		// 一覧
		ImGui::Begin("Hierarchy");
		for (auto* object : scene_->GetObjects()) {
			bool selected = (selected_ == object);

			// group(出口とバリアの紐づけなど)があれば後ろに出す
			const std::string group = object->group.empty() ? "" : " [" + object->group + "]";
			if (ImGui::Selectable((object->name + "(" + object->tag + ")" + group + "##" + std::to_string(object->GetID())).c_str(), selected)) {
				selected_ = object;
				gizmoCtx_.editingInstance = 0;
			}
		}
		ImGui::End();

		// 詳細
		ImGui::Begin("Inspector");
		if (selected_) {
			DrawInspector(selected_);

			ImGui::Separator();
			// 追加
			if (auto* model = dynamic_cast<Model*>(selected_)) {
			}
			ImGui::Separator();

			// 削除
			if (ImGui::Button("削除")) {
				PushUndo();
				scene_->RemoveObject(selected_);
				selected_ = nullptr;
			}
		}
		ImGui::End();

		// 編集中切り替え
		ImGui::Begin("Mode");
		bool editMode = scene_->IsEditMode();
		if (ImGui::Checkbox("編集モード", &editMode)) {
			scene_->SetEditMode(editMode);
		}
		ImGui::End();

		ImGui::Begin("セーブ/ロード");

		ImGui::TextUnformatted("resources/");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(200.0f);
		ImGui::InputText("##filename", &currentFileName_);
		ImGui::SameLine();
		ImGui::TextUnformatted(".json");

		if (ImGui::Button("セーブ")) {
			Save();
		}
		if (ImGui::Button("ロード")) {
			selected_ = nullptr;

			scene_->Clear();
			if (std::filesystem::exists("Resources/Debug/SceneEditor/" + currentFileName_ + ".json")) {
				Load("Resources/Debug/SceneEditor/" + currentFileName_ + ".json");
			}
		}
		if (ImGui::Button("追加ロード")) {
			selected_ = nullptr;

			if (std::filesystem::exists("Resources/Debug/SceneEditor/" + currentFileName_ + ".json")) {
				Load("Resources/Debug/SceneEditor/" + currentFileName_ + ".json");
			} else {
				scene_->Clear();
			}
		}
		ImGui::End();

		// アセットブラウザ
		ImGui::Begin("Asset Brouser");
		const char* items[]
		{
			"WhiteCube",
			"Wall",
			"Floor"
		};
		ImGui::Combo(
			"Model",
			&selectedAssetIndex_,
			items,
			IM_ARRAYSIZE(items));

		// 地形(床・壁など)は、まとめて描画するモデルで作る。インスタンスは後から何個でも追加できる
		ImGui::Checkbox("まとめて描画(地形用)", &addInstanced_);

		if (ImGui::Button("追加")) {
			auto& asset = GameContext::GetInstance().Asset();
			PushUndo();

			if (addInstanced_) {
				// インスタンシング描画用モデル(1個から始める)
				scene_->AddObject(asset.LoadInstancedModel(selectedAssetDir_[selectedAssetIndex_], selectedAssetPath_[selectedAssetIndex_], 1));
			} else {
				// 単体描画用モデル
				scene_->AddObject(asset.LoadModel(selectedAssetDir_[selectedAssetIndex_], selectedAssetPath_[selectedAssetIndex_]));
			}
		}
		ImGui::End();

		// タイル単位の配置
		DrawTilePaintUI(camera);

		// ギズモ(タイルの配置中は出さない。クリックで動かしてしまわないように)
		if (tileTool_ != kTileToolNone) {
			gizmoCtx_.isActive = false;
		} else if (selected_) {
			if (ImGuizmo::IsUsing() && !wasUsing_) {
				PushUndo();
			}
			wasUsing_ = ImGuizmo::IsUsing();

			ImGuizmo::SetOrthographic(false);
			ImGuizmo::BeginFrame();

			float view[16];
			float proj[16];
			ToFloat16(view, (camera->viewMatrix_));
			ToFloat16(proj, (camera->projectionMatrix_));
			if (auto* model = dynamic_cast<Model*>(selected_)) {
				float modelMat[16];
				ToFloat16(modelMat, (MakeAffineMatrix(model->GetTransform())));


				if (ImGui::RadioButton("Move", gizmoMode_ == 0)) gizmoMode_ = 0;
				ImGui::SameLine();
				if (ImGui::RadioButton("Rotate", gizmoMode_ == 1)) gizmoMode_ = 1;
				ImGui::SameLine();
				if (ImGui::RadioButton("Scale", gizmoMode_ == 2)) gizmoMode_ = 2;

				// スナップ設定
				ImGui::Checkbox("Snap", &useSnap_);
				switch (gizmoMode_) {
				case 0:
					ImGui::DragFloat("Move Snap", &moveSnap_, 0.1f, 0.01f, 100.0f);
					break;

				case 1:
					ImGui::DragFloat("Rotate Snap", &rotateSnap_, 1.0f, 1.0f, 180.0f);
					break;

				case 2:
					ImGui::DragFloat("Scale Snap", &scaleSnap_, 0.01f, 0.01f, 10.0f);
					break;
				}

				ImGuizmo::OPERATION op;
				switch (gizmoMode_) {
				case 0:
					op = ImGuizmo::TRANSLATE;
					gizmoCtx_.snap[0] = moveSnap_;
					gizmoCtx_.snap[1] = moveSnap_;
					gizmoCtx_.snap[2] = moveSnap_;
					break;
				case 1:
					op = ImGuizmo::ROTATE;
					gizmoCtx_.snap[0] = rotateSnap_;
					break;
				case 2:
					op = ImGuizmo::SCALE;
					gizmoCtx_.snap[0] = scaleSnap_;
					break;
				}
				gizmoCtx_.isActive = selected_ != nullptr;
				gizmoCtx_.target = selected_;
				gizmoCtx_.op = op;
				for (int i = 0; i < 16; ++i) {
					gizmoCtx_.view[i] = view[i];
					gizmoCtx_.proj[i] = proj[i];
					gizmoCtx_.modelMatrix[i] = modelMat[i];
				};
				gizmoCtx_.useSnap = useSnap_;

			} else if (auto* model = dynamic_cast<InstancedModel*>(selected_)) {
				auto transforms = model->GetTransforms();

				// アクセス範囲修正(インスタンスを消したときも、ギズモが範囲外を触らないようにそろえる)
				editingInstance_ = std::clamp(editingInstance_, 0, int(transforms.size()) - 1);
				gizmoCtx_.editingInstance = editingInstance_;

				float modelMat[16];
				ToFloat16(modelMat, MakeAffineMatrix(transforms[editingInstance_]));

				if (ImGui::RadioButton("Move", gizmoMode_ == 0)) gizmoMode_ = 0;
				ImGui::SameLine();
				if (ImGui::RadioButton("Rotate", gizmoMode_ == 1)) gizmoMode_ = 1;
				ImGui::SameLine();
				if (ImGui::RadioButton("Scale", gizmoMode_ == 2)) gizmoMode_ = 2;

				// スナップ設定
				ImGui::Checkbox("Snap", &useSnap_);
				switch (gizmoMode_) {
				case 0:
					ImGui::DragFloat("Move Snap", &moveSnap_, 0.1f, 0.01f, 100.0f);
					break;

				case 1:
					ImGui::DragFloat("Rotate Snap", &rotateSnap_, 1.0f, 1.0f, 180.0f);
					break;

				case 2:
					ImGui::DragFloat("Scale Snap", &scaleSnap_, 0.01f, 0.01f, 10.0f);
					break;
				}
				ImGui::Checkbox("UseRangeSelect", &gizmoCtx_.useRangeSelect);
				if (gizmoCtx_.useRangeSelect) {
					ImGui::DragInt("Min", &gizmoCtx_.minRange, 1, 0, int(transforms.size()));
					ImGui::DragInt("Max", &gizmoCtx_.maxRange, 1, 0, int(transforms.size()));
				}
				ImGui::Checkbox("EditAllInstances", &gizmoCtx_.editAllInstances);

				ImGuizmo::OPERATION op;
				switch (gizmoMode_) {
				case 0:
					op = ImGuizmo::TRANSLATE;
					gizmoCtx_.snap[0] = moveSnap_;
					gizmoCtx_.snap[1] = moveSnap_;
					gizmoCtx_.snap[2] = moveSnap_;
					break;
				case 1:
					op = ImGuizmo::ROTATE;
					gizmoCtx_.snap[0] = rotateSnap_;
					break;
				case 2:
					op = ImGuizmo::SCALE;
					gizmoCtx_.snap[0] = scaleSnap_;
					break;
				}
				gizmoCtx_.isActive = selected_ != nullptr;
				gizmoCtx_.target = selected_;
				gizmoCtx_.op = op;
				for (int i = 0; i < 16; ++i) {
					gizmoCtx_.view[i] = view[i];
					gizmoCtx_.proj[i] = proj[i];
					gizmoCtx_.modelMatrix[i] = modelMat[i];
				};
				gizmoCtx_.useSnap = useSnap_;
			}
		}

		if (ImGui::IsKeyDown(ImGuiKey_LeftCtrl) &&
			ImGui::IsKeyPressed(ImGuiKey_Z)) {
			Undo();
		}

		if (ImGui::IsKeyDown(ImGuiKey_LeftCtrl) &&
			ImGui::IsKeyPressed(ImGuiKey_Y)) {
			Redo();
		}
	}
#endif
}

void SceneEditor::DrawInspector(SceneObject* object) {
#ifdef USE_IMGUI
	auto& input = GameContext::GetInstance().Input();

	ImGui::InputText("tag", &object->tag);
	ImGui::InputText("group", &object->group); // 出口のバリアなら出口の向き(north など)

	// トランスフォーム等
	if (ImGui::CollapsingHeader("Transform") && !ImGuizmo::IsUsing()) {
		// モデル
		if (auto* model = dynamic_cast<Model*>(object)) {
			Transform transform = model->GetTransform();
			ImGui::DragFloat3("Scale", &transform.scale.x, gizmoCtx_.snap[2]);
			ImGui::DragFloat3("Rotate", &transform.rotate.x, gizmoCtx_.snap[1]);
			ImGui::DragFloat3("Translate", &transform.translate.x, gizmoCtx_.snap[0]);
			model->SetTransform(transform);
		}

		// インスタンシング描画モデル
		if (auto* model = dynamic_cast<InstancedModel*>(object)) {
			auto transforms = model->GetTransforms();

			Vector3 addTranslate = {};
			if (input.keyboard.IsTrigger(DIK_LEFT)) {
				addTranslate.x = -moveSnap_;
			}
			if (input.keyboard.IsTrigger(DIK_RIGHT)) {
				addTranslate.x = moveSnap_;
			}
			if (input.keyboard.IsTrigger(DIK_UP)) {
				addTranslate.z = moveSnap_;
			}
			if (input.keyboard.IsTrigger(DIK_DOWN)) {
				addTranslate.z = -moveSnap_;
			}

			if (input.keyboard.IsTrigger(DIK_LEFT) || input.keyboard.IsTrigger(DIK_RIGHT) ||
				input.keyboard.IsTrigger(DIK_UP) || input.keyboard.IsTrigger(DIK_DOWN)) {

				// Shift: 次のインスタンスへコピーして移動(最後まで来たら、インスタンスを追加する)
				if (input.keyboard.IsPress(DIK_LSHIFT)) {
					PushUndo();

					if (gizmoCtx_.useRangeSelect) {
						// 範囲ごと、その後ろへコピー(足りない分は追加)
						const int r = gizmoCtx_.maxRange + 1 - gizmoCtx_.minRange;
						for (int i = gizmoCtx_.minRange; i <= gizmoCtx_.maxRange && i < int(transforms.size()); i++) {
							if (i + r < model->GetNumInstance()) {
								model->SetTransforms(i + r, transforms[i]);
							} else {
								model->AddInstance(transforms[i]);
							}
						}
						gizmoCtx_.minRange += r;
						gizmoCtx_.maxRange += r;
						if (editingInstance_ + 1 >= model->GetNumInstance()) {
							model->AddInstance(transforms[editingInstance_]);
						}
						editingInstance_++;
					} else {
						// 1個コピー
						if (editingInstance_ + 1 >= model->GetNumInstance()) {
							model->AddInstance(transforms[editingInstance_]);
						} else {
							model->SetTransforms(editingInstance_ + 1, transforms[editingInstance_]);
						}
						editingInstance_++;
					}
					transforms = model->GetTransforms();
				}

				transforms[editingInstance_].translate += addTranslate;
			}

			int count = model->GetNumInstance();
			ImGui::DragInt("Instance", &editingInstance_, 1, 0, count - 1);

			// アクセス範囲修正
			editingInstance_ = std::clamp(editingInstance_, 0, int(transforms.size()) - 1);
			gizmoCtx_.editingInstance = editingInstance_;

			Transform t = transforms[editingInstance_];

			ImGui::DragFloat3("Scale", &t.scale.x, gizmoCtx_.snap[2]);
			ImGui::DragFloat3("Rotate", &t.rotate.x, gizmoCtx_.snap[0]);
			ImGui::DragFloat3("Translate", &t.translate.x, gizmoCtx_.snap[0]);

			model->SetTransforms(editingInstance_, t);

			// インスタンスの追加・削除(数の上限はない)
			ImGui::Text("インスタンス数: %d", model->GetNumInstance());
			if (ImGui::Button("複製して追加")) {
				// 今のインスタンスと同じ位置に足して、それを選ぶ
				PushUndo();
				model->AddInstance(model->GetTransforms()[editingInstance_]);
				editingInstance_ = model->GetNumInstance() - 1;
			}
			ImGui::SameLine();
			// 最後の1個は消さない(全部消すときはオブジェクトごと削除する)
			ImGui::BeginDisabled(model->GetNumInstance() <= 1);
			if (ImGui::Button("このインスタンスを削除")) {
				PushUndo();
				model->RemoveInstance(editingInstance_);
				editingInstance_ = std::clamp(editingInstance_, 0, model->GetNumInstance() - 1);
			}
			ImGui::EndDisabled();
			gizmoCtx_.editingInstance = editingInstance_;
		}

		// スプライト
		if (auto* sprite = dynamic_cast<Sprite*>(object)) {
			Vector2 position = sprite->GetPosition();
			Vector2 size = sprite->GetSize();
			float rotate = sprite->GetRotation();
			Vector4 color = sprite->GetColor();
			ImGui::DragFloat2("Position", &position.x, 0.5f);
			ImGui::DragFloat2("Size", &size.x, 0.5f);
			ImGui::DragFloat("Rotate", &rotate, 0.5f);
			ImGui::DragFloat4("Color", &color.x, 0.5f);
			sprite->SetPosition(position);
			sprite->SetSize(size);
			sprite->SetRotation(rotate);
			sprite->SetColor(color);
		}
	}
#endif
}

void SceneEditor::Save() {
#ifdef USE_IMGUI
	nlohmann::json root;
	root["objects"] = nlohmann::json::array();

	for (auto* object : scene_->GetObjects()) {
		if (auto* model = dynamic_cast<Model*>(object)) {
			nlohmann::json object;
			object["type"] = "Model";
			object["name"] = model->name;
			object["tag"] = model->tag;
			if (!model->group.empty()) { object["group"] = model->group; } // 出口とバリアの紐づけなど(なければ書かない)
			object["path"] = model->GetDirectoryPath();

			Transform transform = model->GetTransform();
			object["translate"] =
			{
				transform.translate.x,
				transform.translate.y,
				transform.translate.z
			};
			object["rotate"] =
			{
				transform.rotate.x,
				transform.rotate.y,
				transform.rotate.z
			};
			object["scale"] =
			{
				transform.scale.x,
				transform.scale.y,
				transform.scale.z
			};

			root["objects"].push_back(object);
		} else if (auto* model = dynamic_cast<InstancedModel*>(object)) {

			nlohmann::json object;
			object["type"] = "InstancedModel";
			object["name"] = model->name;
			object["tag"] = model->tag;
			if (!model->group.empty()) { object["group"] = model->group; } // 出口とバリアの紐づけなど(なければ書かない)
			object["path"] = model->GetDirectoryPath();

			object["transforms"] = nlohmann::json::array();

			for (const auto& t : model->GetTransforms()) {

				object["transforms"].push_back({
					{"scale", {
						t.scale.x,
						t.scale.y,
						t.scale.z
					}},
					{"rotate", {
						t.rotate.x,
						t.rotate.y,
						t.rotate.z
					}},
					{"translate", {
						t.translate.x,
						t.translate.y,
						t.translate.z
					}}
					});
			}

			root["objects"].push_back(object);
		}
	}

	std::ofstream file("Resources/Debug/SceneEditor/" + currentFileName_ + ".json");
	file << root.dump(4);

	SaveLastFileName();
#endif
}

void SceneEditor::Load(const std::string& path, Vector3 offset) {
	auto& asset = GameContext::GetInstance().Asset();

	std::ifstream file(path);
	nlohmann::json root;
	file >> root;

	for (auto& objectJson : root["objects"]) {
		std::string type = objectJson["type"];

		// モデル
		if (type == "Model") {
			std::unique_ptr<Model> model = asset.LoadModel(objectJson["path"], objectJson["name"]);
			model->tag = objectJson["tag"];
			model->group = objectJson.value("group", std::string{});

			// Transform
			Vector3 scale;
			scale.x = objectJson["scale"][0];
			scale.y = objectJson["scale"][1];
			scale.z = objectJson["scale"][2];
			Vector3 rotate;
			rotate.x = objectJson["rotate"][0];
			rotate.y = objectJson["rotate"][1];
			rotate.z = objectJson["rotate"][2];
			Vector3 translate;
			translate.x = objectJson["translate"][0] + offset.x;
			translate.y = objectJson["translate"][1] + offset.y;
			translate.z = objectJson["translate"][2] + offset.z;
			model->SetTransform({ scale, rotate, translate });

			scene_->AddObject(std::move(model));
		} else if (type == "InstancedModel") {
			if (objectJson["transforms"].empty()) { continue; } // インスタンスがなければ作らない

			std::unique_ptr<InstancedModel> model;

			model = asset.LoadInstancedModel(objectJson["path"], objectJson["name"], int(objectJson["transforms"].size()));
			model->tag = objectJson["tag"];
			model->group = objectJson.value("group", std::string{});

			std::vector<Transform> transforms;
			for (auto& json : objectJson["transforms"]) {

				Transform t;

				t.scale = {
					json["scale"][0],
					json["scale"][1],
					json["scale"][2]
				};

				t.rotate = {
					json["rotate"][0],
					json["rotate"][1],
					json["rotate"][2]
				};

				t.translate = {
					json["translate"][0],
					json["translate"][1],
					json["translate"][2]
				};
				t.translate += offset;

				transforms.push_back(t);
			}

			model->SetTransforms(transforms);
			scene_->AddObject(std::move(model));
		}
	}

	SaveLastFileName();
}

std::string SceneEditor::SerializeScene() {
#ifdef USE_IMGUI
	nlohmann::json root;
	root["objects"] = nlohmann::json::array();

	for (auto* object : scene_->GetObjects()) {
		if (auto* model = dynamic_cast<Model*>(object)) {
			nlohmann::json object;
			object["type"] = "Model";
			object["name"] = model->name;
			object["tag"] = model->tag;
			if (!model->group.empty()) { object["group"] = model->group; } // 出口とバリアの紐づけなど(なければ書かない)
			object["path"] = model->GetDirectoryPath();

			Transform transform = model->GetTransform();
			object["translate"] =
			{
				transform.translate.x,
				transform.translate.y,
				transform.translate.z
			};
			object["rotate"] =
			{
				transform.rotate.x,
				transform.rotate.y,
				transform.rotate.z
			};
			object["scale"] =
			{
				transform.scale.x,
				transform.scale.y,
				transform.scale.z
			};

			root["objects"].push_back(object);
		} else if (auto* model = dynamic_cast<InstancedModel*>(object)) {
			nlohmann::json object;
			object["type"] = "InstancedModel";
			object["name"] = model->name;
			object["tag"] = model->tag;
			if (!model->group.empty()) { object["group"] = model->group; } // 出口とバリアの紐づけなど(なければ書かない)
			object["path"] = model->GetDirectoryPath();

			object["transforms"] = nlohmann::json::array();

			for (const auto& t : model->GetTransforms()) {
				object["transforms"].push_back({
					{"scale", {
						t.scale.x,
						t.scale.y,
						t.scale.z
					}},
					{"rotate", {
						t.rotate.x,
						t.rotate.y,
						t.rotate.z
					}},
					{"translate", {
						t.translate.x,
						t.translate.y,
						t.translate.z
					}}
					});
			}

			root["objects"].push_back(object);
		}
	}

	return root.dump(4);
#endif
}

void SceneEditor::DeserializeScene(const std::string& jsonText) {
#ifdef USE_IMGUI
	selected_ = nullptr;
	gizmoCtx_.isActive = false;
	gizmoCtx_.target = nullptr;

	nlohmann::json root = nlohmann::json::parse(jsonText);
	scene_->Clear();

	for (auto& objectJson : root["objects"]) {
		std::string type = objectJson["type"];

		// モデル
		if (type == "Model") {
			auto& asset = GameContext::GetInstance().Asset();
			std::unique_ptr<Model> model = asset.LoadModel(objectJson["path"], objectJson["name"]);
			model->tag = objectJson["tag"];
			model->group = objectJson.value("group", std::string{});

			// Transform
			Vector3 scale;
			scale.x = objectJson["scale"][0];
			scale.y = objectJson["scale"][1];
			scale.z = objectJson["scale"][2];
			Vector3 rotate;
			rotate.x = objectJson["rotate"][0];
			rotate.y = objectJson["rotate"][1];
			rotate.z = objectJson["rotate"][2];
			Vector3 translate;
			translate.x = objectJson["translate"][0];
			translate.y = objectJson["translate"][1];
			translate.z = objectJson["translate"][2];
			model->SetTransform({ scale, rotate, translate });

			scene_->AddObject(std::move(model));
		} else if (type == "InstancedModel") {

			auto& asset = GameContext::GetInstance().Asset();
			int count = static_cast<int>(objectJson["transforms"].size());
			if (count == 0) { continue; } // インスタンスがなければ作らない
			std::unique_ptr<InstancedModel> model = asset.LoadInstancedModel(
				objectJson["path"],
				objectJson["name"], count);
			model->tag = objectJson["tag"];
			model->group = objectJson.value("group", std::string{});

			for (int i = 0; i < count; i++) {
				Transform t;

				auto& json = objectJson["transforms"][i];

				t.scale = {
					json["scale"][0],
					json["scale"][1],
					json["scale"][2]
				};

				t.rotate = {
					json["rotate"][0],
					json["rotate"][1],
					json["rotate"][2]
				};

				t.translate = {
					json["translate"][0],
					json["translate"][1],
					json["translate"][2]
				};

				model->SetTransforms(i, t);
			}

			scene_->AddObject(std::move(model));
		}
	}
#endif
}

void SceneEditor::PushUndo() {
#ifdef USE_IMGUI
	undoStack_.push_back({
		SerializeScene()
		});

	redoStack_.clear();
#endif
}

void SceneEditor::Undo() {
#ifdef USE_IMGUI
	if (undoStack_.empty()) {
		return;
	}

	redoStack_.push_back({
		SerializeScene()
		});

	undoRequest_ = true;
#endif
}

void SceneEditor::Redo() {
#ifdef USE_IMGUI
	if (redoStack_.empty()) {
		return;
	}

	undoStack_.push_back({
		SerializeScene()
		});

	redoRequest_ = true;
#endif
}

bool SceneEditor::GetMouseRay(Ray3D& ray) {
	auto& ctx = GameContext::GetInstance();
	Camera* camera = ctx.Render().GetCamera();
	const Vector2 sceneSize = ctx.GetWindowSize();
	if (!camera || sceneSize.x <= 0.0f || sceneSize.y <= 0.0f) { return false; }

	// シーンの画像の左上からの位置にする(画像はウィンドウの左上にあるとは限らない)
	const Vector2 mousePos = ctx.Input().mouse.GetPosition() - ctx.GetSceneOrigin();

	float ndcX = (mousePos.x / sceneSize.x) * 2.0f - 1.0f;
	float ndcY = 1.0f - (mousePos.y / sceneSize.y) * 2.0f;

	Vector4 nearPoint = { ndcX, ndcY, 0, 1 };
	Vector4 farPoint = { ndcX, ndcY, 1, 1 };

	Matrix4x4 inverseVP = Inverse(camera->viewMatrix_ * camera->projectionMatrix_);

	nearPoint = TransformVector(nearPoint, inverseVP);
	farPoint = TransformVector(farPoint, inverseVP);
	nearPoint /= nearPoint.w;
	farPoint /= farPoint.w;

	// マウス位置に向けたレイ
	ray.origin = { nearPoint.x, nearPoint.y, nearPoint.z };
	ray.direction = Normalize(Vector3{ {farPoint.x - nearPoint.x},{farPoint.y - nearPoint.y},{farPoint.z - nearPoint.z} }); // 方向ベクトル
	return true;
}

void SceneEditor::ClickSelect() {
	Ray3D ray;
	if (!GetMouseRay(ray)) { return; }

	float nearest = FLT_MAX;

	auto objects = scene_->GetObjects();
	for (auto& object : objects) {
		if (auto* model = dynamic_cast<Model*>(object)) {
			Vector3 pos = model->GetTransform().translate;
			Vector3 size = model->GetTransform().scale;
			AABB3D aabb = { pos - size / 2.0f, pos + size / 2.0f };
			if (CheckCollision(aabb, ray)) {
				float  distance = Length(pos - ray.origin);
				if (nearest > distance) {
					nearest = distance;

					selected_ = model;
				}
			}

		} else if (auto* model = dynamic_cast<InstancedModel*>(object)) {
			std::vector<Transform> transforms;

			// 全インスタンスのトランスフォーム追加
			for (auto& transform : model->GetTransforms()) {
				transforms.push_back(transform);
			}

			for (int i = 0; i < transforms.size(); ++i) {
				Vector3 pos = transforms[i].translate;
				Vector3 size = transforms[i].scale;
				AABB3D aabb = { pos - size / 2.0f, pos + size / 2.0f };
				if (CheckCollision(aabb, ray)) {
					float  distance = Length(transforms[i].translate - ray.origin);
					if (nearest > distance) {
						nearest = distance;

						selected_ = model;
						editingInstance_ = i;
					}
				}
			}
		}
	}
}

void SceneEditor::SaveLastFileName() {
	nlohmann::json json;
	json["fileName"] = currentFileName_;
	std::ofstream file("Resources/Debug/SceneEditor/Initialize/LastFile.json");

	file << json.dump(4);
}

#ifdef USE_IMGUI
// ---- タイル単位の配置 ----

bool SceneEditor::GetMouseTile(int& tileX, int& tileZ) {
	if (!GameContext::GetInstance().IsSceneWindowHovered()) { return false; }

	Ray3D ray;
	if (!GetMouseRay(ray)) { return false; }

	// 床の上の面(高さ0)と交わる位置
	constexpr float kMinDirectionY = 1e-4f;
	if (std::abs(ray.direction.y) < kMinDirectionY) { return false; }
	const float t = -ray.origin.y / ray.direction.y;
	if (t < 0.0f) { return false; }
	const Vector3 hit = ray.origin + ray.direction * t;

	tileX = ToTileIndex(hit.x, kTileSize);
	tileZ = ToTileIndex(hit.z, kTileSize);
	return true;
}

InstancedModel* SceneEditor::FindTileModel(int tool, bool create) {
	return FindGroupModel(tool, std::string{}, create);
}

InstancedModel* SceneEditor::FindGroupModel(int tool, const std::string& group, bool create) {
	const TilePreset& preset = kTilePresets[tool];
	for (SceneObject* object : scene_->GetObjects()) {
		auto* model = dynamic_cast<InstancedModel*>(object);
		if (model && model->tag == preset.tag && model->group == group) { return model; }
	}
	if (!create) { return nullptr; }

	// まだなければ作る(1個目は呼び出し側で置き直す)
	auto model = GameContext::GetInstance().Asset().LoadInstancedModel(preset.directory, preset.file, 1);
	model->tag = preset.tag;
	model->group = group;
	InstancedModel* created = model.get();
	scene_->AddObject(std::move(model));
	return created;
}

InstancedModel* SceneEditor::FindTileOwner(const std::string& tag, int tileX, int tileZ, int& index) {
	for (SceneObject* object : scene_->GetObjects()) {
		auto* model = dynamic_cast<InstancedModel*>(object);
		if (!model || model->tag != tag) { continue; }
		index = FindTileInstance(model, tileX, tileZ);
		if (index >= 0) { return model; }
	}
	index = -1;
	return nullptr;
}

void SceneEditor::RemoveSceneObject(SceneObject* object) {
	if (selected_ == object) {
		selected_ = nullptr;
		gizmoCtx_.isActive = false;
		gizmoCtx_.target = nullptr;
	}
	scene_->RemoveObject(object);
}

void SceneEditor::RemoveTileInstance(InstancedModel* model, int index) {
	if (model->GetNumInstance() <= 1) {
		// 最後の1個はオブジェクトごと消す
		RemoveSceneObject(model);
		return;
	}

	model->RemoveInstance(index);
	if (selected_ == model) {
		editingInstance_ = std::clamp(editingInstance_, 0, model->GetNumInstance() - 1);
		gizmoCtx_.editingInstance = editingInstance_;
	}
}

int SceneEditor::FindTileInstance(InstancedModel* model, int tileX, int tileZ) const {
	const auto& transforms = model->GetTransforms();
	for (int i = 0; i < int(transforms.size()); ++i) {
		const Transform& t = transforms[i];
		// 大きさ0は、以前の「数を先に決める」作り方で残った空き
		const float scale = (std::max)({ std::abs(t.scale.x), std::abs(t.scale.y), std::abs(t.scale.z) });
		if (scale < kHiddenScale) { continue; }
		if (ToTileIndex(t.translate.x, kTileSize) == tileX && ToTileIndex(t.translate.z, kTileSize) == tileZ) {
			return i;
		}
	}
	return -1;
}

bool SceneEditor::PaintTile(int tool, int tileX, int tileZ) {
	const TilePreset& preset = kTilePresets[tool];
	const Transform transform = {
		{ kTileScale, kTileScale, kTileScale },
		{ 0.0f, 0.0f, 0.0f },
		{ tileX * kTileSize, preset.y, tileZ * kTileSize }
	};

	// もう置いてある(出口に紐づいたバリアも含めて)
	int index = -1;
	if (FindTileOwner(preset.tag, tileX, tileZ, index)) { return false; }

	InstancedModel* model = FindTileModel(tool, false);
	if (!model) {
		// 新しく作ったモデルは1個目を使う
		model = FindTileModel(tool, true);
		model->SetTransforms(0, transform);
		return true;
	}
	model->AddInstance(transform);
	return true;
}

bool SceneEditor::EraseTile(int tool, int tileX, int tileZ) {
	// 出口に紐づいたバリアも消せる
	int index = -1;
	InstancedModel* model = FindTileOwner(kTilePresets[tool].tag, tileX, tileZ, index);
	if (!model) { return false; }
	RemoveTileInstance(model, index);
	return true;
}

void SceneEditor::UpdateTilePaint() {
	if (tileTool_ == kTileToolExit) {
		UpdateExitTool();
		return;
	}

	auto& ctx = GameContext::GetInstance();
	auto& mouse = ctx.Input().mouse;
	const bool paint = mouse.IsPress(MouseButton::Left);
	const bool erase = !paint && mouse.IsPress(MouseButton::Right);

	if (!paint && !erase) {
		// ドラッグの終わり
		isTileStroke_ = false;
		hasLastStrokeTile_ = false;
		tileStrokeSnapshot_.clear();
		return;
	}

	if (!isTileStroke_) {
		// シーンの上で押し始めたときだけ始める(ほかのウィンドウの操作で置かないように)
		const bool triggered = mouse.IsTrigger(MouseButton::Left) || mouse.IsTrigger(MouseButton::Right);
		if (!triggered || !ctx.IsSceneWindowHovered()) { return; }
		isTileStroke_ = true;
		isTileStrokeChanged_ = false;
		tileStrokeSnapshot_ = SerializeScene();
	}

	int tileX = 0;
	int tileZ = 0;
	if (!GetMouseTile(tileX, tileZ)) {
		hasLastStrokeTile_ = false; // シーンの外に出たら、戻ったところからつなぎ直す
		return;
	}

	// 前のフレームのマスから今のマスまで、間のマスも埋める(速く動かしても抜けないように)
	const int fromX = hasLastStrokeTile_ ? lastStrokeTileX_ : tileX;
	const int fromZ = hasLastStrokeTile_ ? lastStrokeTileZ_ : tileZ;
	const int steps = (std::max)(std::abs(tileX - fromX), std::abs(tileZ - fromZ));
	bool changed = false;
	for (int i = 0; i <= steps; ++i) {
		const float rate = steps > 0 ? float(i) / float(steps) : 1.0f;
		const int x = int(std::lround(fromX + (tileX - fromX) * rate));
		const int z = int(std::lround(fromZ + (tileZ - fromZ) * rate));
		changed |= paint ? PaintTile(tileTool_, x, z) : EraseTile(tileTool_, x, z);
	}
	lastStrokeTileX_ = tileX;
	lastStrokeTileZ_ = tileZ;
	hasLastStrokeTile_ = true;

	if (changed && !isTileStrokeChanged_) {
		// 1回のドラッグで、Undo は1回分(始めたときの状態に戻る)
		undoStack_.push_back(tileStrokeSnapshot_);
		redoStack_.clear();
		isTileStrokeChanged_ = true;
	}
}

void SceneEditor::DrawTilePaintUI(Camera* camera) {
	ImGui::Begin("タイル配置");
	ImGui::RadioButton("オフ(選択・ギズモ)", &tileTool_, kTileToolNone);
	for (int i = 0; i < kTilePresetCount; ++i) {
		ImGui::RadioButton(kTilePresets[i].label, &tileTool_, i);
		ImGui::SameLine();
	}
	ImGui::RadioButton("出口", &tileTool_, kTileToolExit);

	if (tileTool_ == kTileToolExit) {
		// 出口の向き
		ImGui::RadioButton("自動", &exitDirection_, kExitDirectionAuto);
		for (int i = 0; i < kExitDirectionCount; ++i) {
			ImGui::SameLine();
			ImGui::RadioButton(kExitDirections[i].label, &exitDirection_, i);
		}
		ImGui::TextUnformatted("左クリック: 置く(同じ向きの出口は移動) / 右クリック: 消す");
		ImGui::TextUnformatted("出口を置くと、その出口のバリアも置き直します");
	} else if (tileTool_ != kTileToolNone) {
		ImGui::TextUnformatted("左クリック・ドラッグ: 置く / 右クリック・ドラッグ: 消す");
	}
	if (tileTool_ != kTileToolNone && !scene_->IsEditMode()) {
		ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "編集モードのときだけ置けます");
	}

	// 出口とバリアの紐づけの状態
	ImGui::Separator();
	for (int i = 0; i < kExitDirectionCount; ++i) {
		InstancedModel* barrier = FindGroupModel(kBarrierTool, kExitDirections[i].key, false);
		ImGui::Text("%s: %s / バリア %d", kExitDirections[i].label, FindExit(i) ? "出口あり" : "出口なし",
			barrier ? barrier->GetNumInstance() : 0);
	}
	if (ImGui::Button("バリアを近い出口に紐づける(古い部屋データ用)")) {
		PushUndo();
		lastLinkCount_ = LinkBarriersToExits();
	}
	if (lastLinkCount_ >= 0) {
		ImGui::Text("%d 個を紐づけました(保存すると反映されます)", lastLinkCount_);
	}
	ImGui::End();

	if (tileTool_ == kTileToolNone || !scene_->IsEditMode() || !camera) { return; }

	// 出口の道具では、出口に紐づいたバリアに枠を出す
	if (tileTool_ == kTileToolExit) {
		for (int i = 0; i < kExitDirectionCount; ++i) {
			InstancedModel* barrier = FindGroupModel(kBarrierTool, kExitDirections[i].key, false);
			if (!barrier) { continue; }
			for (const Transform& t : barrier->GetTransforms()) {
				const int x = ToTileIndex(t.translate.x, kTileSize);
				const int z = ToTileIndex(t.translate.z, kTileSize);
				DrawTileRect(camera, x, z, x, z, kLinkedBarrierColor, kLinkedBarrierThickness);
			}
		}
	}

	// マウスのあるタイルに枠を出す
	int tileX = 0;
	int tileZ = 0;
	if (!GetMouseTile(tileX, tileZ)) { return; }

	const bool erasing = GameContext::GetInstance().Input().mouse.IsPress(MouseButton::Right);
	if (tileTool_ == kTileToolExit) {
		// 出口は 3x3 マス。向きも出す
		DrawTileRect(camera, tileX - kExitHalfTiles, tileZ - kExitHalfTiles, tileX + kExitHalfTiles, tileZ + kExitHalfTiles,
			erasing ? kEraseColor : kExitColor, kCursorThickness);
		ImGui::SetTooltip("%s", erasing ? "消す" : kExitDirections[ChooseExitDirection(tileX, tileZ)].label);
	} else {
		DrawTileRect(camera, tileX, tileZ, tileX, tileZ, erasing ? kEraseColor : kTilePresets[tileTool_].color, kCursorThickness);
	}
}

void SceneEditor::DrawTileRect(Camera* camera, int minX, int minZ, int maxX, int maxZ, unsigned int color, float thickness) {
	auto& ctx = GameContext::GetInstance();
	const Vector2 origin = ctx.GetSceneOrigin();
	const Vector2 size = ctx.GetWindowSize();
	const Matrix4x4 viewProjection = camera->viewMatrix_ * camera->projectionMatrix_;
	const float half = kTileSize * 0.5f;
	const float left = minX * kTileSize - half;
	const float right = maxX * kTileSize + half;
	const float back = minZ * kTileSize - half;
	const float front = maxZ * kTileSize + half;
	const Vector3 corners[4] = {
		{ left,  0.0f, back },
		{ right, 0.0f, back },
		{ right, 0.0f, front },
		{ left,  0.0f, front },
	};
	ImVec2 points[4];
	for (int i = 0; i < 4; ++i) {
		Vector4 clip = TransformVector(Vector4{ corners[i].x, corners[i].y, corners[i].z, 1.0f }, viewProjection);
		if (clip.w <= 0.0f) { return; } // カメラの後ろ
		const float ndcX = clip.x / clip.w;
		const float ndcY = clip.y / clip.w;
		points[i] = ImVec2(origin.x + (ndcX + 1.0f) * 0.5f * size.x, origin.y + (1.0f - ndcY) * 0.5f * size.y);
	}
	// シーンの画像の外にははみ出さない
	ImDrawList* drawList = ImGui::GetForegroundDrawList();
	drawList->PushClipRect(ImVec2(origin.x, origin.y), ImVec2(origin.x + size.x, origin.y + size.y), true);
	drawList->AddQuad(points[0], points[1], points[2], points[3], ImU32(color), thickness);
	drawList->PopClipRect();
}

// ---- 出口 ----

void SceneEditor::UpdateExitTool() {
	auto& ctx = GameContext::GetInstance();
	auto& mouse = ctx.Input().mouse;
	const bool place = mouse.IsTrigger(MouseButton::Left);
	const bool erase = mouse.IsTrigger(MouseButton::Right);
	if (!place && !erase) { return; }

	int tileX = 0;
	int tileZ = 0;
	if (!GetMouseTile(tileX, tileZ)) { return; }

	if (place) {
		PushUndo();
		PlaceExit(ChooseExitDirection(tileX, tileZ), tileX, tileZ);
	} else {
		const int direction = FindExitAt(tileX, tileZ);
		if (direction < 0) { return; }
		PushUndo();
		RemoveExit(direction);
	}
}

Vector2 SceneEditor::GetRoomCenter() {
	bool found = false;
	Vector2 minPos{};
	Vector2 maxPos{};
	for (SceneObject* object : scene_->GetObjects()) {
		auto* model = dynamic_cast<InstancedModel*>(object);
		if (!model || model->tag != kTilePresets[kFloorTool].tag) { continue; }
		for (const Transform& t : model->GetTransforms()) {
			const float scale = (std::max)({ std::abs(t.scale.x), std::abs(t.scale.y), std::abs(t.scale.z) });
			if (scale < kHiddenScale) { continue; }
			const Vector2 p = { t.translate.x, t.translate.z };
			minPos = found ? Vector2{ (std::min)(minPos.x, p.x), (std::min)(minPos.y, p.y) } : p;
			maxPos = found ? Vector2{ (std::max)(maxPos.x, p.x), (std::max)(maxPos.y, p.y) } : p;
			found = true;
		}
	}
	if (!found) { return { 0.0f, 0.0f }; }
	return { (minPos.x + maxPos.x) * 0.5f, (minPos.y + maxPos.y) * 0.5f };
}

int SceneEditor::ChooseExitDirection(int tileX, int tileZ) {
	if (exitDirection_ != kExitDirectionAuto) { return exitDirection_; }

	// 部屋の中心から見て、離れている方の軸の向き
	const Vector2 center = GetRoomCenter();
	const float dx = tileX * kTileSize - center.x;
	const float dz = tileZ * kTileSize - center.y;
	if (std::abs(dx) >= std::abs(dz)) {
		return dx >= 0.0f ? 1 : 3; // 東 / 西
	}
	return dz >= 0.0f ? 0 : 2; // 北 / 南
}

Model* SceneEditor::FindExit(int direction) {
	for (SceneObject* object : scene_->GetObjects()) {
		auto* model = dynamic_cast<Model*>(object);
		if (model && model->tag == kExitDirections[direction].tag) { return model; }
	}
	return nullptr;
}

int SceneEditor::FindExitAt(int tileX, int tileZ) {
	for (int i = 0; i < kExitDirectionCount; ++i) {
		Model* exit = FindExit(i);
		if (!exit) { continue; }
		const Vector3& pos = exit->GetTransform().translate;
		const int exitX = ToTileIndex(pos.x, kTileSize);
		const int exitZ = ToTileIndex(pos.z, kTileSize);
		if (std::abs(tileX - exitX) <= kExitHalfTiles && std::abs(tileZ - exitZ) <= kExitHalfTiles) { return i; }
	}
	return -1;
}

void SceneEditor::PlaceExit(int direction, int tileX, int tileZ) {
	const float exitSize = kTileSize * float(kExitHalfTiles * 2 + 1);
	const Transform transform = {
		{ exitSize, kExitHeightScale, exitSize },
		{ 0.0f, 0.0f, 0.0f },
		{ tileX * kTileSize, 0.0f, tileZ * kTileSize }
	};

	// 同じ向きの出口は1つだけ(あれば移動する)
	Model* exit = FindExit(direction);
	if (!exit) {
		auto model = GameContext::GetInstance().Asset().LoadModel(kExitModelDirectory, kExitModelFile);
		model->tag = kExitDirections[direction].tag;
		exit = model.get();
		scene_->AddObject(std::move(model));
	}
	exit->SetTransform(transform);

	RebuildExitBarrier(direction);
}

void SceneEditor::RemoveExit(int direction) {
	if (Model* exit = FindExit(direction)) { RemoveSceneObject(exit); }
	if (InstancedModel* barrier = FindGroupModel(kBarrierTool, kExitDirections[direction].key, false)) {
		RemoveSceneObject(barrier);
	}
}

void SceneEditor::RebuildExitBarrier(int direction) {
	const ExitDirection& dir = kExitDirections[direction];
	Model* exit = FindExit(direction);
	if (!exit) { return; }

	// 前のバリアは消す
	if (InstancedModel* old = FindGroupModel(kBarrierTool, dir.key, false)) { RemoveSceneObject(old); }

	const Vector3& pos = exit->GetTransform().translate;
	const int exitX = ToTileIndex(pos.x, kTileSize);
	const int exitZ = ToTileIndex(pos.z, kTileSize);
	// 部屋の内側への向きと、横の向き
	const int inX = -dir.dx;
	const int inZ = -dir.dz;
	const int sideX = std::abs(dir.dz);
	const int sideZ = std::abs(dir.dx);

	auto hasWall = [this](int x, int z) {
		int index = -1;
		return FindTileOwner(kTilePresets[kWallTool].tag, x, z, index) != nullptr;
		};

	// 内側へたどり、両横が壁で、真ん中が空いている列(壁の切れ目)を探す。なければ出口のすぐ内側
	int rowX = exitX + inX * (kExitHalfTiles + 1);
	int rowZ = exitZ + inZ * (kExitHalfTiles + 1);
	for (int step = 0; step <= kDoorwaySearchTiles; ++step) {
		const int x = exitX + inX * step;
		const int z = exitZ + inZ * step;
		if (!hasWall(x, z) &&
			hasWall(x + sideX * kDoorwaySideOffset, z + sideZ * kDoorwaySideOffset) &&
			hasWall(x - sideX * kDoorwaySideOffset, z - sideZ * kDoorwaySideOffset)) {
			rowX = x;
			rowZ = z;
			break;
		}
	}

	// 3マス置く(この出口の group にする)
	const float y = kTilePresets[kBarrierTool].y;
	InstancedModel* barrier = FindGroupModel(kBarrierTool, dir.key, true);
	for (int offset = -kExitHalfTiles; offset <= kExitHalfTiles; ++offset) {
		const Transform t = {
			{ kTileScale, kTileScale, kTileScale },
			{ 0.0f, 0.0f, 0.0f },
			{ (rowX + sideX * offset) * kTileSize, y, (rowZ + sideZ * offset) * kTileSize }
		};
		if (offset == -kExitHalfTiles) {
			barrier->SetTransforms(0, t); // 作ったときの1個目
		} else {
			barrier->AddInstance(t);
		}
	}
}

int SceneEditor::LinkBarriersToExits() {
	InstancedModel* source = FindTileModel(kBarrierTool, false);
	if (!source) { return 0; }

	// 紐づけるものを先に決める(移しながら消すと番号がずれるので)
	struct Move { int index; int direction; };
	std::vector<Move> moves;
	const auto& transforms = source->GetTransforms();
	for (int i = 0; i < int(transforms.size()); ++i) {
		const Transform& t = transforms[i];
		const float scale = (std::max)({ std::abs(t.scale.x), std::abs(t.scale.y), std::abs(t.scale.z) });
		if (scale < kHiddenScale) { continue; } // 空きは紐づけない

		// いちばん近い出口
		int nearest = -1;
		float nearestDistance = kLinkDistance;
		for (int d = 0; d < kExitDirectionCount; ++d) {
			Model* exit = FindExit(d);
			if (!exit) { continue; }
			const Vector3& p = exit->GetTransform().translate;
			const float distance = Length(Vector2{ t.translate.x - p.x, t.translate.z - p.z });
			if (distance <= nearestDistance) {
				nearestDistance = distance;
				nearest = d;
			}
		}
		if (nearest >= 0) { moves.push_back({ i, nearest }); }
	}

	// 出口ごとのモデルへ移す
	for (const Move& move : moves) {
		const Transform t = source->GetTransforms()[move.index];
		InstancedModel* target = FindGroupModel(kBarrierTool, kExitDirections[move.direction].key, false);
		if (target) {
			target->AddInstance(t);
		} else {
			FindGroupModel(kBarrierTool, kExitDirections[move.direction].key, true)->SetTransforms(0, t);
		}
	}
	// 移したものを、後ろから消す(全部移したらオブジェクトごと消える)
	for (auto it = moves.rbegin(); it != moves.rend(); ++it) {
		RemoveTileInstance(source, it->index);
	}
	return int(moves.size());
}
#endif