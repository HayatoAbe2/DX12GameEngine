#pragma once

// 炎上が発動したときの値(発動した瞬間の値で固定し、燃えている途中では変えない)
struct BurnParam {
	float damage = 0.0f;	// 1回のダメージ
	float interval = 1.0f;	// ダメージの間隔(秒)
	float duration = 0.0f;	// 燃える時間(秒)
};

// 撃った側(プレイヤー)の炎上の補正。パッシブが ModifyBurn で書き足す
struct BurnModifier {
	float buildupRate = 1.0f;	// 溜まる量の倍率
	float damageRate = 1.0f;	// 燃えるダメージの倍率
	float intervalRate = 1.0f;	// 燃える間隔の倍率(小さいほど速く燃える)
	float durationRate = 1.0f;	// 燃える時間の倍率
	float igniteChance = 0.0f;	// 当たったときに、通常の敵の発動に必要な量をまるごと溜める確率(0~1)

	// 確率を重ねる(どちらか一方でも当たれば発動する、として合わせる)
	void AddIgniteChance(float chance) { igniteChance = 1.0f - (1.0f - igniteChance) * (1.0f - chance); }
};

/// <summary>
/// 炎上の蓄積と、燃えている間のダメージ(蓄積型の状態異常)
/// 当たるたびにゲージが溜まり、発動に必要な量に届くと燃え始める。燃えている間は溜まらない
/// しばらく溜まらないと、ゲージは少しずつ減る
/// </summary>
class BurnStatus {
public:
	// 溜める(threshold: 発動に必要な量、param: 発動したときの値)。このとき燃え始めたら true
	bool AddBuildup(float amount, float threshold, const BurnParam& param);
	// 時間を進める(decayDelay: 減り始めるまでの時間、decaySpeed: 減る速さ)
	// 燃えるダメージを与えるタイミングなら、そのダメージを返す(なければ0)
	float Update(float dt, float decayDelay, float decaySpeed);
	// すべて消す
	void Clear();

	bool IsBurning() const { return ticksLeft_ > 0; }
	bool HasBuildup() const { return buildup_ > 0.0f; }
	// ゲージの溜まり具合(0~1)
	float GetBuildupRate() const;
	// 燃えている残り時間の割合(0~1)
	float GetRemainRate() const;
	// 燃え始めてからの時間(秒。演出用)
	float GetIgnitedTime() const { return ignitedTime_; }

private:
	float buildup_ = 0.0f;		// 溜まった量
	float threshold_ = 1.0f;	// 発動に必要な量(最後に溜めたときの値)
	float idleTime_ = 0.0f;		// 最後に溜まってからの時間(秒)

	BurnParam param_;
	int ticksLeft_ = 0;			// 残りのダメージ回数(0なら燃えていない)
	float tickTimer_ = 0.0f;	// 次のダメージまでの経過時間(秒)
	float remainTime_ = 0.0f;	// 燃えている残り時間(秒)
	float totalTime_ = 0.0f;	// 燃える時間の合計(秒)
	float ignitedTime_ = 0.0f;

	static constexpr float kMinInterval = 0.05f;	// 間隔の下限(秒。0にすると毎フレーム何度も当たるのを防ぐ)
};
