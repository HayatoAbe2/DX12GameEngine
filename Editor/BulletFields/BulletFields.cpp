#include "BulletFields.h"

#ifdef USE_IMGUI
#include "Objects/Character/Status/Burn/BurnTuning.h"
#include "Objects/Character/Status/Freeze/FreezeTuning.h"
#include "imgui.h"
#include "Editor/DataFieldInput.h"
#include "Editor/EditorUtil.h"
#include <algorithm>
#include <cmath>
#include <format>

namespace {
	constexpr float kMaxChangeTime = 60.0f;			// 途中変化の時間の入力の上限(秒)
	constexpr float kNewChangeInterval = 0.5f;		// 追加した変化を、最後の変化から何秒後にするか

	// Fields を持つ性質1つ分の入力欄。note: 説明
	template <class T>
	void DrawTrait(const char* label, std::optional<T>& trait, const char* note) {
		EditorUtil::Section(label, trait, T{}, [note](T& value) {
			ImGui::TextDisabled("%s", note);
			T::Fields(value, [](const DataField& field, auto& v) { DataFieldInput::DrawField(field, v); });
		});
	}
}

void BulletFields::DrawBasic(BulletData& b) {
	EditorUtil::DragFloat("ダメージ", &b.damage, 0.1f, -1000.0f, 10000.0f, "%.1f");
	EditorUtil::DragFloat("大きさ(半径)", &b.radius, 0.01f, 0.0f, 20.0f);
	EditorUtil::DragFloat("弾速", &b.speed, 0.1f, 0.0f, 500.0f, "%.1f");
	EditorUtil::DragInt("寿命(フレーム)", &b.lifeTime, 1.0f, 0, 100000);
	ImGui::SameLine();
	ImGui::TextDisabled("= %.2f秒", float(b.lifeTime) / 60.0f);
	EditorUtil::DragFloat("ノックバック", &b.knockback, 0.01f, 0.0f, 20.0f);

	float color[4] = { b.color.x, b.color.y, b.color.z, b.color.w };
	if (ImGui::ColorEdit4("色", color)) {
		b.color = { color[0], color[1], color[2], color[3] };
	}
}

void BulletFields::DrawTraits(BulletData& bullet, User user) {
	const bool isPlayer = user == User::Player;
	auto& t = bullet.traits;

	ImGui::SeparatorText("移動");
	Orbit orbitDefault{};
	orbitDefault.radius = 3.0f;
	orbitDefault.speed = 2.0f;
	EditorUtil::Section("軌道(orbit)", t.move.orbit, orbitDefault, [](Orbit& o) {
		EditorUtil::DragFloat("半径", &o.radius, 0.05f, 0.0f, 50.0f);
		EditorUtil::DragFloat("回転速度", &o.speed, 0.05f, -50.0f, 50.0f);
	});
	Wave waveDefault{};
	waveDefault.amplitude = 1.0f;
	waveDefault.speed = 1.0f;
	waveDefault.maxAngle = 30.0f;
	EditorUtil::Section("蛇行(wave)", t.move.wave, waveDefault, [](Wave& v) {
		EditorUtil::DragFloat("振幅", &v.amplitude, 0.05f, 0.0f, 50.0f);
		EditorUtil::DragFloat("速さ", &v.speed, 0.05f, 0.0f, 50.0f);
		EditorUtil::DragFloat("最大角度(度)", &v.maxAngle, 0.5f, 0.0f, 180.0f, "%.1f");
	});
	Accel accelDefault{};
	accelDefault.rate = 1.02f;
	EditorUtil::Section("加速(accel)", t.move.accel, accelDefault, [](Accel& a) {
		EditorUtil::DragFloat("加速率(毎フレーム掛ける)", &a.rate, 0.001f, 0.0f, 2.0f, "%.3f");
	});
	Boomerang boomerangDefault{};
	boomerangDefault.distance = 8.0f;
	boomerangDefault.returnSpeed = bullet.speed;
	EditorUtil::Section("ブーメラン(boomerang)", t.move.boomerang, boomerangDefault, [](Boomerang& b) {
		ImGui::TextDisabled("遅くなりながら飛び、止まったら撃った人へ戻ります。敵は突き抜けます");
		EditorUtil::DragFloat("飛ぶ距離", &b.distance, 0.05f, 0.0f, 50.0f);
		EditorUtil::DragFloat("戻る速さ(最高)", &b.returnSpeed, 0.1f, 0.0f, 200.0f, "%.1f");
	});
	DrawTrait("追尾(homing)", t.move.homing, isPlayer ? "近くの敵の方へ曲がります。壁の向こうの敵は狙いません" : "プレイヤーの方へ曲がります。壁の向こうにいる間は狙いません");
	DrawTrait("光線(beam)", t.move.beam, "撃った瞬間に壁まで届き、相手を突き抜けます。寿命は光が残る時間です");

	ImGui::SeparatorText("飛んでいる間");
	if (isPlayer) { DrawTrait("引き寄せ(pull)", t.around.pull, "まわりの敵を弾の方へ引き寄せます。強敵・ボスには効きにくくなります。壁に当たると消えずに止まります"); }
	DrawTrait("弾を消す(eraseBullet)", t.around.eraseBullet, "触れた相手の弾を消します(光線は消せません)");

	ImGui::SeparatorText("何かに当たったとき");
	Explode explodeDefault{};
	explodeDefault.radius = 3.0f;
	explodeDefault.damage = bullet.damage;
	EditorUtil::Section("爆発(explode)", t.onHitAnything.explode, explodeDefault, [](Explode& e) {
		EditorUtil::DragFloat("半径", &e.radius, 0.05f, 0.0f, 50.0f);
		EditorUtil::DragFloat("ダメージ", &e.damage, 0.1f, 0.0f, 10000.0f, "%.1f");
	});

	ImGui::SeparatorText("壁に当たったとき");
	Ricochet ricochetDefault{};
	ricochetDefault.count = 2;
	ricochetDefault.onHitEnemy = false;
	ricochetDefault.toEnemy = false;
	EditorUtil::Section("跳弾(ricochet)", t.onHitWall.ricochet, ricochetDefault, [](Ricochet& r) {
		EditorUtil::DragInt("回数", &r.count, 0.1f, 0, 100);
	});

	ImGui::SeparatorText(isPlayer ? "敵に当たったとき" : "プレイヤーに当たったとき");
	Piercing piercingDefault{};
	piercingDefault.count = 1;
	EditorUtil::Section("貫通(piercing)", t.onHitEnemy.piercing, piercingDefault, [](Piercing& p) {
		EditorUtil::DragInt("貫通回数", &p.count, 0.1f, 0, 100);
		EditorUtil::DragFloat("同じ敵へのヒット間隔(秒)", &p.hitInterval, 0.01f, 0.0f, 10.0f);
		ImGui::TextDisabled("別の敵にはすぐ当たります。0なら、重なっている間毎フレーム当たります");
	});
	Slow slowDefault{};
	slowDefault.rate = 50.0f;
	slowDefault.time = 2.0f;
	EditorUtil::Section("減速(slow)", t.onHitEnemy.slow, slowDefault, [](Slow& s) {
		ImGui::TextDisabled("減速の割合と時間は、ゲーム側で固定値(5秒・0.4倍)です");
		EditorUtil::DragFloat("割合(%)(未反映)", &s.rate, 0.5f, 0.0f, 100.0f, "%.1f");
		EditorUtil::DragFloat("時間(秒)(未反映)", &s.time, 0.05f, 0.0f, 60.0f);
	});
	Burn burnDefault{};
	burnDefault.stack = 20.0f;
	EditorUtil::Section("炎上(burn)", t.onHitEnemy.burn, burnDefault, [isPlayer](Burn& b) {
		EditorUtil::DragFloat("蓄積量(1回)", &b.stack, 0.5f, 0.0f, 10000.0f, "%.1f");
		ImGui::TextDisabled("当たるたびに相手の炎上ゲージに溜まり、満タンで燃えます(爆発・範囲攻撃にも乗ります)");
		// 何回当てると発動するか(発動に必要な量は Tuning の Status/Burn にある)
		if (b.stack > 0.0f) {
			const BurnTuning& tuning = BurnTuning::Get();
			auto hits = [&](float threshold) { return int(std::ceil(threshold / b.stack)); };
			if (isPlayer) {
				ImGui::Text("発動まで: 通常 %d 回 / 強敵 %d 回 / ボス %d 回",
					hits(tuning.stack.thresholdNormal), hits(tuning.stack.thresholdElite), hits(tuning.stack.thresholdBoss));
			} else {
				ImGui::Text("発動まで: %d 回", hits(tuning.stack.thresholdPlayer));
			}
			ImGui::Text("発動時: %.1f ダメージ × %d 回(%.1f 秒ごと)", tuning.damage,
				(std::max)(int(std::round(tuning.stack.duration / (std::max)(tuning.interval, 0.05f))), 1), tuning.interval);
		}
	});
	Freeze freezeDefault{};
	freezeDefault.stack = 1.0f;
	EditorUtil::Section("凍結(freeze)", t.onHitEnemy.freeze, freezeDefault, [isPlayer](Freeze& f) {
		EditorUtil::DragFloat("スタック数(1回)", &f.stack, 0.05f, 0.0f, 1000.0f, "%.2f");
		ImGui::TextDisabled("溜まるほど相手の移動が遅くなり、必要な数に届くと凍ります(爆発・範囲攻撃にも乗ります)");
		// 何回当てると凍るか(必要な数は Tuning の Status/Freeze にある)
		if (f.stack > 0.0f) {
			const FreezeTuning& tuning = FreezeTuning::Get();
			auto hits = [&](float threshold) { return int(std::ceil(threshold / f.stack)); };
			if (isPlayer) {
				ImGui::Text("凍るまで: 通常 %d 回 / 強敵 %d 回 / ボス %d 回",
					hits(tuning.stack.thresholdNormal), hits(tuning.stack.thresholdElite), hits(tuning.stack.thresholdBoss));
			} else {
				ImGui::Text("凍るまで: %d 回", hits(tuning.stack.thresholdPlayer));
			}
			ImGui::Text("凍る時間: %.1f 秒 / 凍る直前の速さ: %.0f%%", tuning.stack.duration, tuning.minSpeedRate * 100.0f);
		}
	});
	if (isPlayer) { DrawTrait("電撃(volt)", t.onHitEnemy.volt, "当たった敵から、近くの敵へ次々に伝わります"); }
}

void BulletFields::DrawChanges(std::vector<BulletChange>& changes) {
	EditorUtil::Note("起こる時間は、弾を撃ってからの秒数です。かける時間が0なら、すぐに変わります");

	int removeIndex = -1;
	int duplicateIndex = -1;
	ImGui::PushID("changes");
	for (int i = 0; i < int(changes.size()); ++i) {
		BulletChange& change = changes[i];
		ImGui::PushID(i);
		// ### から後ろだけがIDになるので、時間や種類を変えても開いたまま
		const std::string label = std::format("{:.2f}秒: {}###change", change.time, DataFieldInput::TypeLabel(change.action));
		ImGui::SetNextItemOpen(true, ImGuiCond_FirstUseEver);
		if (ImGui::TreeNode(label.c_str())) {
			if (ImGui::Button("複製")) { duplicateIndex = i; }
			ImGui::SameLine();
			if (ImGui::Button("削除")) { removeIndex = i; }
			EditorUtil::DragFloat("起こる時間(秒)", &change.time, 0.01f, 0.0f, kMaxChangeTime);
			DataFieldInput::Draw("起こること", change.action);
			if (std::holds_alternative<SplitChange>(change.action)) {
				ImGui::TextDisabled("広がり360で全方向。残りの寿命と、この後の変化は引き継ぎます");
			}
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	ImGui::PopID();

	if (duplicateIndex >= 0) {
		const BulletChange copy = changes[duplicateIndex];
		changes.insert(changes.begin() + duplicateIndex + 1, copy);
	}
	if (removeIndex >= 0) { changes.erase(changes.begin() + removeIndex); }

	if (ImGui::Button("途中変化を追加")) {
		BulletChange change;
		if (!changes.empty()) { change.time = changes.back().time + kNewChangeInterval; }
		changes.push_back(change);
	}

	// 時間の早い順に並べ直す(入力中に動くと編集しにくいので、操作が終わってから)
	if (!ImGui::IsAnyItemActive()) {
		std::stable_sort(changes.begin(), changes.end(), [](const BulletChange& a, const BulletChange& b) { return a.time < b.time; });
	}
}
#else
void BulletFields::DrawBasic(BulletData&) {}
void BulletFields::DrawTraits(BulletData&, User) {}
void BulletFields::DrawChanges(std::vector<BulletChange>&) {}
#endif
