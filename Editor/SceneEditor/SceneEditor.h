#pragma once
#include <vector>
#include <memory>
#include "Engine/Asset/Resource/Resource.h"
#include "Engine/Scene/BaseScene/BaseScene.h"
#include "Engine/Math/CollisionShape/Ray.h"
#include <Externals/nlohmann/json.hpp>

#ifdef USE_IMGUI
#include "imgui_stdlib.h"
#include "GizmoCtx.h"
#endif

class SceneEditor {
public:
	SceneEditor();
	void Update();
	void Draw(Camera* camera);

	void DrawInspector(SceneObject* object);

	void Save();
	void Load(const std::string& path, Vector3 offset = Vector3{0,0,0});

	std::string SerializeScene();
	void DeserializeScene(const std::string& jsonText);

	BaseScene* scene_;
#ifdef USE_IMGUI
	GizmoCtx gizmoCtx_{};
#endif
private:
	void PushUndo();
	void Undo();
	void Redo();

	// 選択
	void ClickSelect();

	// マウスの位置へのレイ(シーンの画像の上の位置から作る)。カメラがなければ false
	bool GetMouseRay(Ray3D& ray);

#ifdef USE_IMGUI
	// ---- タイル単位の配置(床・壁・バリア) ----
	static constexpr int kTileToolNone = -1;	// 配置しない(通常の選択・ギズモ)
	static constexpr float kTileSize = 1.5f;	// タイルの大きさ(MapTile と同じ)

	// 左ドラッグで置く・右ドラッグで消す(Update で呼ぶ)
	void UpdateTilePaint();
	// 道具の選択(ウィンドウ)と、マウスのあるタイルの枠
	void DrawTilePaintUI(Camera* camera);
	// マウスのあるタイル(シーンの上でなければ false)
	bool GetMouseTile(int& tileX, int& tileZ);
	// 道具の種類で、どこにも紐づいていない(group が空の)モデル。create なら、なければ作る
	InstancedModel* FindTileModel(int tool, bool create);
	// tag と group が一致するモデル。create なら、なければ作る(1個目は呼び出し側で置き直す)
	InstancedModel* FindGroupModel(int tool, const std::string& group, bool create);
	// そのタイルにあるインスタンスの番号(なければ -1。大きさ0の空きは数えない)
	int FindTileInstance(InstancedModel* model, int tileX, int tileZ) const;
	// そのタイルに tag のインスタンスを持っているモデル(group は問わない)。なければ nullptr
	InstancedModel* FindTileOwner(const std::string& tag, int tileX, int tileZ, int& index);
	// インスタンスを消す(最後の1個ならオブジェクトごと)
	void RemoveTileInstance(InstancedModel* model, int index);
	// オブジェクトを消す(選択中なら選択を外す)
	void RemoveSceneObject(SceneObject* object);
	// 置く・消す(変えたら true)
	bool PaintTile(int tool, int tileX, int tileZ);
	bool EraseTile(int tool, int tileX, int tileZ);
	// タイルの範囲(両端を含む)の枠を、シーンの画像の上に描く
	void DrawTileRect(Camera* camera, int minX, int minZ, int maxX, int maxZ, unsigned int color, float thickness);

	// ---- 出口(決まった大きさ。置くと、その出口のバリアも自動で置く) ----
	static constexpr int kExitDirectionAuto = -1;	// 部屋の中心から見た向きで決める
	void UpdateExitTool();
	// 向き(kExitDirections の番号)。手で選んでいなければ、部屋の中心から見た向き
	int ChooseExitDirection(int tileX, int tileZ);
	// 部屋の中心(床の範囲の中心。床がなければ原点)
	Vector2 GetRoomCenter();
	Model* FindExit(int direction);
	// そのタイルを含む出口の向き(なければ -1)
	int FindExitAt(int tileX, int tileZ);
	void PlaceExit(int direction, int tileX, int tileZ);
	void RemoveExit(int direction);
	// 出口のバリアを置き直す(出口から部屋の内側へたどり、壁の切れ目に3マス置く)
	void RebuildExitBarrier(int direction);
	// 紐づいていないバリアを、近い出口に紐づける(古い部屋データ用)。紐づけた数を返す
	int LinkBarriersToExits();

	int tileTool_ = kTileToolNone;
	int exitDirection_ = kExitDirectionAuto;
	int lastLinkCount_ = -1;	// 前回の紐づけで紐づけた数(表示用。まだなら -1)
	bool isTileStroke_ = false;			// ドラッグ中
	bool isTileStrokeChanged_ = false;	// このドラッグで変えたか(Undo は1回のドラッグで1回分)
	std::string tileStrokeSnapshot_;	// ドラッグを始めたときの状態(Undo 用)
	bool hasLastStrokeTile_ = false;	// 前のフレームで触ったマスがあるか
	int lastStrokeTileX_ = 0;			// 前のフレームで触ったマス(間を埋めるのに使う)
	int lastStrokeTileZ_ = 0;
#endif

	// 最後に操作したファイル更新
	void SaveLastFileName();

	std::vector<std::unique_ptr<Resource>> resources_;
	SceneObject* selected_;
	std::string selectedAssetDir_[3] = { "Resources/Debug/whiteCube", "Resources/Models/block", "Resources/Models/Floor",};
	std::string selectedAssetPath_[3] = { "whiteCube.obj", "block.obj", "floor.obj" };
	int selectedAssetIndex_ = 0;
	int gizmoMode_ = 0;

	std::vector<std::string> undoStack_;
	std::vector<std::string> redoStack_;
	bool wasUsing_ = false;

	bool useSnap_ = false;
	float moveSnap_ = 1.0f;
	float rotateSnap_ = std::numbers::pi_v<float> / 4.0f;
	float scaleSnap_ = 0.1f;

	int editingInstance_ = 0;

	bool undoRequest_ = false;
	bool redoRequest_ = false;

	bool addInstanced_ = true; // 追加するときに、まとめて描画するモデル(インスタンシング)で作るか

	// ファイルパス
	std::string currentFileName_ = "SceneData";
};

