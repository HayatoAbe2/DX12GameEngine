#pragma once
#include "GameCommon.h"
#include "Map/Room/RoomData.h"
#include <string>
#include <vector>

class FloorManager;
class Player;

/// <summary>
/// 次の部屋説明(出入口ごとのアイコン)
/// プレイヤーとの距離で表示する情報を増やす
///  遠距離(画面外): 小さく、部屋と報酬のアイコンだけ
///  中距離: 通常の大きさのアイコン + 難易度の星
///  近距離: さらに部屋と報酬の名前、星に「難易度」
/// </summary>
class NextRoomUI {
public:
	NextRoomUI(FloorManager* floorManager, Player* player);

	void Update();
	void Draw();

private:
	// 出入口1つ分の表示
	struct Marker {
		std::unique_ptr<Sprite> roomIcon;
		std::unique_ptr<Sprite> rewardIcon;
		std::string roomIconName;	// 読み込み済みの画像名(変わったときだけ読み直す)
		std::string rewardIconName;

		Vector2 pos{};				// 部屋アイコンの中心(画面座標)
		float scale = 1.0f;			// アイコンの大きさの倍率
		float starAlpha = 0.0f;		// 星の濃さ(中距離で表示)
		float labelAlpha = 0.0f;	// 名前の濃さ(近距離で表示)
		bool textOnLeft = false;	// 画面の右寄りなら文字をアイコンの左に出す

		bool hasReward = false;
		int difficulty = kNoDifficulty;
		std::string roomLabel;
		std::string rewardLabel;
	};

	// 画像を設定(同じ画像なら読み直さない)
	void SetIcon(std::unique_ptr<Sprite>& sprite, std::string& current, const std::string& name);
	// 部屋タイプのアイコン名と色
	static void RoomIconOf(RoomType type, std::string& name, Vector4& color);
	// 報酬の名前("お金 30" など)
	static std::string RewardLabelOf(const RewardPlan& reward);
	// 報酬アイコンの色(武器はレアリティ色)
	static Vector4 RewardColorOf(const RewardPlan& reward);
	// 0～1になめらかにつなぐ
	static float SmoothStep(float edge0, float edge1, float x);

	std::vector<Marker> markers_;

	// ---- 見た目 ----
	const float iconSize_ = 80.0f;
	const float rewardIconSize_ = 60.0f;
	const Vector2 rewardOffset_ = { 0.0f, 65.0f };	// 部屋アイコンから報酬アイコンまで(倍率込みで縮む)
	const float kMinScale = 0.5f;					// 遠距離での大きさ
	const float kScreenMargin = 48.0f;				// 画面外のとき、画面端から離す余白
	const float kTextGap = 10.0f;					// アイコンと文字の間
	const float kStarFontSize = 26.0f;
	const float kLabelFontSize = 24.0f;

	// ---- 距離(ワールド座標でのプレイヤーとの距離) ----
	const float kFullSizeDistance = 12.0f;	// これより近いと通常の大きさ
	const float kSmallDistance = 24.0f;		// これより遠いと最小の大きさ
	const float kStarDistance = 14.0f;		// これより近いと星を表示(中距離)
	const float kLabelDistance = 7.0f;		// これより近いと名前を表示(近距離)
	const float kFadeRange = 2.0f;			// 表示の切り替えにかける距離

	FloorManager* floorManager_ = nullptr;
	Player* player_ = nullptr;
};
