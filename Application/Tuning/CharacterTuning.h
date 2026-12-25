#pragma once

// ============================================================
// プレイヤー・キャラクター周りの調整値
// 値は Resources/Data/Tuning/<グループ名>.json から読み込まれ、
// ImGui の「Tuning」ウィンドウで変更・保存できる
// (ここに書いてある値は、JSON にキーがないときの既定値)
// ============================================================

/// <summary>
/// プレイヤーの調整値(グループ "Player")
/// </summary>
struct PlayerTuning {
	// ---- 基本 ----
	float maxHp = 100.0f;			// 最大HP(フロア開始時)
	float radius = 0.5f;			// 当たり判定の半径
	float weight = 10.0f;			// 重さ(ぶつかったときの押し出しに関係)
	float moveSpeed = 10.0f;		// 移動の速さ(武器の重さで減る前)
	float interactRadius = 1.5f;	// アイテムを拾える範囲

	// ---- 回避 ----
	float dodgeDuration = 0.32f;		// 回避にかかる時間(秒)
	float dodgeDistance = 3.75f;		// 回避で進む距離
	float dodgeInvincibleTime = 0.32f;	// 回避を始めてからの無敵時間(秒)
	float rollAnimTime = 0.38f;			// 転がるアニメーションの長さ(秒)
	float dodgeCooldown = 1.0f;			// 回避を始めてから、次に回避できるまでの時間(秒)

	// ---- 被弾 ----
	float stunTime = 0.25f;				// 被弾時のスタン時間(動けない時間)
	float invincibleAfterStun = 0.75f;	// スタンが終わってからの無敵時間(動けるが、ダメージを受けない)
	float knockbackSpeed = 20.0f;		// 被弾時に飛ばされる速さ
	float hitFlashTime = 0.2f;			// 被弾時に光る時間(秒)

	// ---- 落下 ----
	float fallDamageRate = 0.125f;		// 落下ダメージ(最大HPに対する割合)
	float invincibleAfterFall = 1.0f;	// 落下から戻ったときの無敵時間(秒)

	// ---- 自動ターゲット ----
	bool autoAimEnabled = true;
	float autoAimAngle = 90.0f;		// 狙う向きから何度までの敵に合わせるか(度)
	float autoAimRange = 30.0f;		// 合わせる敵までの最大距離

	// ---- 武器を持つ位置 ----
	float weaponHoldDistance = 1.0f;	// プレイヤーの中心から前方への距離
	float weaponHoldHeight = 0.5f;		// 高さ

	static PlayerTuning& Get();
};

/// <summary>
/// 敵の調整値(グループ "Enemy")
/// 敵ごとの値(HP・速さなど)は敵データ(Resources/Data/Enemies)にある。ここは全種類共通の値
/// </summary>
struct EnemyTuning {
	// ---- 基本 ----
	float weight = 50.0f;		// 重さ(ぶつかったときの押し出しに関係)
	float appearTime = 0.7f;	// 出現にかかる時間(秒)。この間は動かない

	// ---- 被弾 ----
	float hitFlashTime = 0.2f;		// 被弾時に赤くなる時間(秒)
	float stunBaseFrames = 10.0f;	// 被弾時のスタン時間(フレーム)。ここから敵データの stunResist を引く
	float slowSpeedRate = 0.4f;		// 鈍化中の移動の速さの倍率
	float slowTime = 5.0f;			// 鈍化の時間(秒)

	// ---- 待機(プレイヤーを見つける前) ----
	float idleMoveSpeedRate = 1.0f / 3.0f;	// うろうろするときの速さ(通常の何倍か)
	float idleMoveTimeMin = 0.5f;			// 歩く時間(秒)
	float idleMoveTimeMax = 2.0f;
	float idleStopTimeMin = 0.5f;			// 止まる時間(秒)
	float idleStopTimeMax = 2.5f;

	// ---- 接近 ----
	float approachTurnIntervalMin = 1.0f / 20.0f;	// 向きを変える(迂回路を組み直す)間隔(秒)
	float approachTurnIntervalMax = 1.0f / 3.0f;

	// ---- 攻撃 ----
	float attackWindupTime = 0.5f;			// 攻撃前の予備動作(膨らむ)を始める、攻撃までの残り時間(秒)
	float attackWindupScale = 1.7f;			// 予備動作で最大どれだけ大きくなるか
	float attackMoveIntervalMin = 0.5f;		// 攻撃中に移動の向きを変える間隔(秒)
	float attackMoveIntervalMax = 0.8f;

	static EnemyTuning& Get();
};

/// <summary>
/// キャラクター共通の調整値(グループ "Character")
/// </summary>
struct CharacterTuning {
	float fallSpeed = 0.7f;	// 穴に落ちる速さ(1フレームあたり)
	float fallTime = 0.5f;	// 落ち始めてから、落下が終わるまでの時間(秒)

	static CharacterTuning& Get();
};

/// <summary>
/// 状態異常の調整値(グループ "Status")
/// 蓄積型: 当たるたびにゲージが溜まり、発動に必要な量(敵の格で変わる)に届くと発動する
/// </summary>
struct StatusTuning {
	// ---- 炎上 ----
	float burnThresholdNormal = 100.0f;	// 発動に必要な量(通常の敵)
	float burnThresholdElite = 200.0f;	// 発動に必要な量(強敵の部屋の敵)
	float burnThresholdBoss = 400.0f;	// 発動に必要な量(ボスの部屋の敵)
	float burnDecayDelay = 2.0f;		// 最後に溜まってから、ゲージが減り始めるまでの時間(秒)
	float burnDecaySpeed = 25.0f;		// ゲージが減る速さ(1秒あたり)
	float burnDuration = 4.0f;			// 燃える時間(秒)
	float burnInterval = 0.5f;			// 燃えるダメージの間隔(秒)
	float burnDamage = 2.0f;			// 燃えるダメージ(1回)
	float igniteGemChance = 0.1f;		// 炎の宝石: 当たったときに炎上させる確率(0~1)

	// ---- 凍結 ----
	float freezeThresholdNormal = 5.0f;	// 凍るのに必要なスタック数(通常の敵)
	float freezeThresholdElite = 10.0f;	// 凍るのに必要なスタック数(強敵の部屋の敵)
	float freezeThresholdBoss = 20.0f;	// 凍るのに必要なスタック数(ボスの部屋の敵)
	float freezeDecayDelay = 2.0f;		// 最後に溜まってから、スタックが減り始めるまでの時間(秒)
	float freezeDecaySpeed = 1.0f;		// スタックが減る速さ(1秒あたり)
	float freezeDuration = 2.0f;		// 凍る時間(秒)
	float freezeMinSpeedRate = 0.4f;	// 凍る直前の移動の速さの倍率(スタックが溜まるほどこの値に近づく)

	static StatusTuning& Get();
};

/// <summary>
/// 戦闘カメラの調整値(グループ "Camera")
/// プレイヤーと生きている敵が全員、余白を残して映るように引いたり寄ったりする
/// </summary>
struct CameraTuning {
	float characterPadding = 2.0f;	// キャラの半径に足す、周りの余裕(ワールドの長さ)
	float screenMarginX = 0.85f;	// 画面の横幅の何割の内側に収めるか(0~1)
	float screenMarginY = 0.75f;	// 画面の縦幅の何割の内側に収めるか(上のHPなどのUIの分、横より狭く)
	float maxScale = 1.6f;			// いちばん引いたときの距離(通常の何倍か)
	float followSpeed = 6.0f;		// 注視点が目標へ近づく速さ(大きいほど速い)
	float zoomOutSpeed = 3.0f;		// 引く速さ(敵が画面から出ないよう早めに)
	float zoomInSpeed = 1.5f;		// 寄る速さ(ゆっくり戻す)

	static CameraTuning& Get();
};

/// <summary>
/// 射撃の間隔(次の弾を撃てるまで)の表示の調整値(グループ "ShotCooldown")
/// 足元の輪・照準の輪・銃口の光・撃てるようになった知らせ。見比べられるよう、それぞれ切り替えられる
/// </summary>
struct ShotCooldownTuning {
	// ---- 表示の切り替え ----
	bool showBar = false;			// 以前の画面中央のバー
	bool showFootRing = true;		// 足元の輪
	bool showReticle = true;		// 照準の輪
	bool showMuzzleGlow = true;		// 銃口の光
	bool showReadyFlash = true;		// 撃てるようになった瞬間の知らせ(光の輪と音)

	// 連射間隔がこれより短い武器は、輪の満ちていく表示と知らせを出さない(秒)
	float minCoolTime = 0.4f;

	// ---- 足元の輪 ----
	float footRingRadius = 1.1f;	// 半径(ワールドの長さ)
	float footRingTrackAlpha = 0.25f;	// 満ちていない部分の濃さ

	// ---- 照準 ----
	float reticleRadius = 20.0f;			// 輪の半径(UI座標)
	float reticleGamepadDistance = 150.0f;	// コントローラーのとき、プレイヤーからどれだけ離して出すか(UI座標)

	// ---- 銃口の光 ----
	float muzzleGlowSize = 0.6f;	// いちばん大きいときの大きさ(ワールドの長さ)

	// ---- 撃てるようになった知らせ ----
	float readyFlashTime = 0.3f;		// 光の輪が広がって消えるまでの時間(秒)
	float readyFlashScale = 1.8f;		// 光の輪がどこまで広がるか(足元の輪の何倍か)
	float readySoundVolume = 0.35f;		// 音の大きさ

	static ShotCooldownTuning& Get();
};

// すべての調整値を登録する(ImGui に出すため、シーンの初期化で呼ぶ)
void RegisterCharacterTuning();
