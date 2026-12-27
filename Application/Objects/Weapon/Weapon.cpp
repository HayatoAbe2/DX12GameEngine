#include "Weapon.h"
#include "Sound/SePlayer.h"
#include "Objects/Character/Enemy/Enemy.h"
#include "Objects/Character/Player/Player.h"
#include "Effect/CameraShake/CameraShake.h"
#include "Map/MapCheck.h"
#include <algorithm>
#include <cassert>
#include <cfloat>
#include <cmath>
#include <numbers>

namespace {
	// 1発だけ撃つ武器で、撃つ数が増えたときの弾どうしの角度(度)
	constexpr float kExtraShotAngle = 12.0f;
	// 範囲攻撃を複数置くときの間隔(範囲の半径に対する倍率)
	constexpr float kExtraAreaSpacing = 1.2f;

	// 向きを回す(ラジアン)
	Vector2 RotateDirection(const Vector2& dir, float angle) {
		const float c = std::cos(angle);
		const float s = std::sin(angle);
		return { dir.x * c - dir.y * s, dir.x * s + dir.y * c };
	}
}

Weapon::Weapon(const WeaponData& data, std::unique_ptr<Model> model, std::unique_ptr<Model> shadowModel) :
	data_(data),
	model_(std::move(model)),
	shadowModel_(std::move(shadowModel)),
	charge_(data.stats.maxCharge) {
	// ログ用: この武器の弾であること
	data_.bullet.source = data_.GetDisplayName();

	ApplyModelOffset();
}

void Weapon::SetModelOffset(const WeaponModelOffset& offset) {
	if (data_.modelOffset == offset) { return; } // 変わっていなければ何もしない
	data_.modelOffset = offset;
	ApplyModelOffset();
}

Matrix4x4 Weapon::ApplyModelOffsetToModel(Model* model, const WeaponModelOffset& o) {
	if (!model || !model->GetRootNode()) { return MakeIdentity4x4(); }

	constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;
	Transform correction;
	correction.scale = { o.scale, o.scale, o.scale };
	correction.rotate = o.rotate * kDegToRad;
	correction.translate = o.translate;
	const Matrix4x4 correctionMatrix = MakeAffineMatrix(correction);

	// 静的なモデルは「ノード → モデルのトランスフォーム」の順に掛けて描画されるので、
	// いちばん上のノードに補正を入れると、持っているとき・床に落ちているときの全てに効く
	ModelNode* root = model->GetRootNode();
	const Matrix4x4 base = MakeAffineMatrix(root->transform.scale, root->transform.rotate, root->transform.translate);
	root->localMatrix = base * correctionMatrix;
	return root->localMatrix;
}

void Weapon::ApplyModelColor(Model* model, const WeaponModelOffset& o) {
	if (!model || !model->GetData()) { return; }

	// 何度変えても重ならないよう、毎回モデルデータの元の色から計算する
	const auto& originals = model->GetData()->defaultMaterials_;
	const std::vector<Material*> materials = model->GetMaterials();
	for (size_t i = 0; i < materials.size() && i < originals.size(); ++i) {
		const Vector4 original = originals[i]->GetData().color;
		MaterialData data = materials[i]->GetData();
		data.color = { original.x * o.color.x, original.y * o.color.y, original.z * o.color.z, original.w };
		materials[i]->SetData(data);
	}
}

bool Weapon::GetModelBounds(Model* model, const Matrix4x4& rootMatrix, Vector3& minPos, Vector3& maxPos) {
	minPos = { FLT_MAX, FLT_MAX, FLT_MAX };
	maxPos = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
	if (!model || !model->GetData()) { return false; }
	bool hasVertex = false;
	for (const auto& mesh : model->GetData()->meshes) {
		for (const auto& sub : mesh.subMeshes) {
			for (const auto& v : sub.vertices_) {
				const Vector3 p = TransformVector(Vector3{ v.position.x, v.position.y, v.position.z }, rootMatrix);
				minPos = { (std::min)(minPos.x, p.x), (std::min)(minPos.y, p.y), (std::min)(minPos.z, p.z) };
				maxPos = { (std::max)(maxPos.x, p.x), (std::max)(maxPos.y, p.y), (std::max)(maxPos.z, p.z) };
				hasVertex = true;
			}
		}
	}
	return hasVertex;
}

void Weapon::ApplyModelOffset() {
	const WeaponModelOffset& o = data_.modelOffset;
	const Matrix4x4 rootMatrix = ApplyModelOffsetToModel(model_.get(), o);
	ApplyModelOffsetToModel(shadowModel_.get(), o);
	ApplyModelColor(model_.get(), o);

	// 銃口
	if (o.useMuzzle) {
		muzzleLocal_ = o.muzzle;
		return;
	}
	// 自動: 補正後のモデルで +Z のいちばん先。先端付近の頂点の中心を銃口にする
	muzzleLocal_ = { 0.0f, 0.0f, 0.5f };
	if (!model_ || !model_->GetData()) { return; }
	std::vector<Vector3> points;
	float tip = -FLT_MAX;
	for (const auto& mesh : model_->GetData()->meshes) {
		for (const auto& sub : mesh.subMeshes) {
			for (const auto& v : sub.vertices_) {
				Vector3 p = TransformVector(Vector3{ v.position.x, v.position.y, v.position.z }, rootMatrix);
				points.push_back(p);
				tip = (std::max)(tip, p.z);
			}
		}
	}
	if (points.empty()) { return; }

	constexpr float kTipRange = 0.03f; // 先端からこの距離までの頂点を使う
	Vector3 sum = {};
	int count = 0;
	for (const Vector3& p : points) {
		if (p.z >= tip - kTipRange) {
			sum = sum + p;
			++count;
		}
	}
	muzzleLocal_ = { sum.x / float(count), sum.y / float(count), tip };
}

Vector2 Weapon::ShootPosition(const Vector3& pos, const Vector2& dir, float bulletRadius) const {
	if (hasMuzzle_) {
		// プレイヤー: 銃口から(壁で手前にずらしたときは、そこから動かさない)
		return ToXZ(muzzle_) + (isMuzzleBlocked_ ? Vector2{ 0.0f,0.0f } : dir * bulletRadius);
	}
	// 敵など: 従来どおり
	return ToXZ(pos) + dir * (model_->GetTransform().scale.x + bulletRadius);
}

float Weapon::Trigger(const Vector3& pos, const Vector2& dir, BulletManager* bulletManager, Character* from) {
	// 撃てない
	if (from->GetTeam() == Team::Player && charge_ < 1.0f) {
		return 0;
	}

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	// 溜め(離して発射)
	if (data_.traits.charge) {
		data_.traits.charge->currentTime += ctx.GetDeltatime() / shotModifier_.coolTimeRate;
		data_.traits.charge->currentTime = (std::min)(data_.traits.charge->currentTime, data_.traits.charge->time);
		data_.traits.charge->charging = true;
		SpawnChargeEffect();
		canChange_ = false;
		return 0;
	}

	return Fire(pos, dir, bulletManager, from);
}

void Weapon::Update(const Vector3& pos, const Vector2& dir, BulletManager* bulletManager, Character* from, bool isPress) {
	reloadStartTimer_.Update();
	if (reloadStartTimer_.GetState() == TimerState::Finished) {
		float deltatime = GameContext::GetInstance().GetDeltatime();
		float chargeTime = data_.stats.chargeTime * data_.modifiers[int(ModifierStats::coolTime)].multiply * shotModifier_.reloadRate;
		charge_ = (std::min)(data_.stats.maxCharge, charge_ + deltatime / chargeTime);
	}

	// 連射加速: しばらく撃たなければ元の間隔に戻す(弾切れで撃てない間も撃っていない扱い)
	if (data_.traits.rampUp) {
		RampUpParam& ramp = *data_.traits.rampUp;
		ramp.idleTime += GameContext::GetInstance().GetDeltatime();
		if (ramp.idleTime >= ramp.resetTime) {
			ramp.currentRate = 1.0f;
		}
	}

	if (data_.traits.burst) {
		auto& current = data_.traits.burst->currentCount;
		auto& maxCount = data_.traits.burst->count;
		auto& timer = data_.traits.burst->timer;
		timer.Update();

		if (timer.GetState() == TimerState::Finished && current > 0 && current < maxCount) {
			// 方向は一度目のもので固定
			Fire(pos, data_.traits.burst->dir, bulletManager, from);
		}
	}

	if (data_.traits.charge) {

		if (!isPress && data_.traits.charge->charging) {
			data_.traits.charge->charging = false;
			chargeEffect_ = nullptr;
		}
		// チャージしていて離したら1回だけ発射 
		if (!data_.traits.charge->charging && data_.traits.charge->currentTime > 0.0f) {
			Fire(pos, dir, bulletManager, from);
			data_.traits.charge->currentTime = 0.0f;
			canChange_ = true;
		}

		if (chargeEffect_) {
			// 発射される弾と同じ大きさ・位置に出す
			// 位置は溜める前の弾の大きさで決める(大きくなっても中心が前にずれないように)
			float rate = data_.traits.charge->currentTime / data_.traits.charge->time;
			float radius = (data_.bullet.radius + rate * chargeRatio_) * shotModifier_.sizeRate;
			Vector2 center = ShootPosition(pos, dir, data_.bullet.radius);
			float height = hasMuzzle_ ? muzzle_.y : kEnemyMuzzleHeight;
			chargeEffect_->Update({ center.x, height, center.y }, radius, rate);
		}
	}

	// modifireリセット
	data_.modifiers[int(ModifierStats::coolTime)].multiply = 1.0f;
}

void Weapon::Draw() {
	if (chargeEffect_) {
		chargeEffect_->Draw();
	}
}

float Weapon::Fire(const Vector3& pos, const Vector2& dir, BulletManager* bulletManager, Character* from) {
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	// バースト射撃
	if (data_.traits.burst) {
		auto& current = data_.traits.burst->currentCount;
		auto& maxCount = data_.traits.burst->count;
		current++;
		data_.traits.burst->dir = dir;

		if (current < maxCount) {
			// 追加射撃の予約
			data_.traits.burst->timer.Start(data_.traits.burst->interval * shotModifier_.coolTimeRate);
			canChange_ = false;
		} else {
			// 終了
			current = 0;
			canChange_ = true;
		}
	}

	// 位置は溜める前の弾の大きさで決める(溜めエフェクトと同じ中心。溜めても前にずれない)
	Vector2 shootPos = ShootPosition(pos, dir, data_.bullet.radius);

	// ブレ: 撃つ向きを左右にランダムでずらす(撃つ位置はずらさない。複数弾は全体がずれる)
	Vector2 shotDir = dir;
	if (data_.stats.spread > 0.0f && !data_.traits.areaAttack) {
		const float maxAngle = data_.stats.spread * std::numbers::pi_v<float> / 180.0f;
		shotDir = RotateDirection(dir, ctx.RandomFloat(-maxAngle, maxAngle));
	}

	// 撃つ弾(溜めた分を足してから、パッシブの補正を掛ける)
	BulletData bulletData = data_.bullet;
	if (data_.traits.charge) {
		const float rate = data_.traits.charge->currentTime / data_.traits.charge->time;
		bulletData.damage += data_.traits.charge->damage * rate;
		bulletData.radius += rate * chargeRatio_;
	}
	shotModifier_.ApplyTo(bulletData);

	// 一度に撃つ数
	const int baseCount = data_.traits.multiShot ? (std::max)(int(data_.traits.multiShot->count), 1) : 1;
	const int count = baseCount + shotModifier_.extraShots;

	if (data_.traits.areaAttack) {
		// 範囲攻撃の設置(弾は撃たない)。増えた分は、中央から左右交互に並べる
		const float spacing = data_.traits.areaAttack->radius * shotModifier_.sizeRate * kExtraAreaSpacing;
		for (int i = 0; i <= shotModifier_.extraShots; ++i) {
			const float side = float((i + 1) / 2) * (i % 2 == 0 ? -1.0f : 1.0f);
			PlaceArea(pos, dir, bulletManager, from, bulletData.damage, side * spacing);
		}

	} else if (count > 1) {
		// 複数弾
		if (baseCount == 1 || !data_.traits.multiShot->random) {
			// 角度の間隔(数が増えても、武器の設定の間隔のまま外側に足す)
			float stepDegree = baseCount > 1 ? data_.traits.multiShot->maxAngle / float(baseCount - 1) : kExtraShotAngle;
			// 周りを回る弾は、増えたら1周に等しく並べ直す(同じ場所に重ならないように)
			if (data_.bullet.traits.move.orbit && shotModifier_.extraShots > 0) { stepDegree = 360.0f / float(count); }
			const float step = stepDegree * std::numbers::pi_v<float> / 180.0f;
			const float maxAngle = step * float(count - 1);

			for (int i = 0; i < count; ++i) {
				float angle = -maxAngle * 0.5f + step * i;
				float cos = std::cos(angle);
				float sin = std::sin(angle);
				Vector2 rotatedDir{
					shotDir.x * cos - shotDir.y * sin,
					shotDir.x * sin + shotDir.y * cos
				};

				// 弾生成
				std::unique_ptr<Bullet> bullet = std::make_unique<Bullet>(shootPos, rotatedDir, bulletData, from);
				// BulletManagerの管理下に移動
				bulletManager->AddBullet(std::move(bullet));
			}
		}

	} else {

		// 弾生成
		std::unique_ptr<Bullet> bullet = std::make_unique<Bullet>(shootPos, shotDir, bulletData, from);

		// BulletManagerの管理下に移動
		bulletManager->AddBullet(std::move(bullet));
	}

	// 効果音
	SePlayer::Play(L"Resources/Sounds/SE/shoot.mp3");

	// プレイヤーが撃った場合のみ処理
	if (from->GetTeam() == Team::Player) {
		charge_--;
		charge_ = (std::max)(charge_, 0.0f);
		SetChargeStartTimer();

		// カメラシェイク
		CameraShake::Start(ctx.Render().GetCamera(), CameraShake::kShoot);
	}

	// 連射加速: 今の倍率で間隔を返し、次の射撃のために縮める
	if (data_.traits.rampUp) {
		RampUpParam& ramp = *data_.traits.rampUp;
		const float coolTime = data_.stats.shootCoolTime * ramp.currentRate * shotModifier_.coolTimeRate;
		ramp.currentRate = (std::max)(ramp.currentRate * ramp.stepRate, ramp.minRate);
		ramp.idleTime = 0.0f;
		return coolTime;
	}

	return data_.stats.shootCoolTime * shotModifier_.coolTimeRate;
}

void Weapon::PlaceArea(const Vector3& pos, const Vector2& dir, BulletManager* bulletManager, Character* from, float damage, float sideOffset) {
	DamageAreaManager* damageAreaManager = bulletManager->GetDamageAreaManager();
	assert(damageAreaManager && "BulletManager に範囲攻撃の追加先が設定されていません");
	if (!damageAreaManager) { return; }

	const AreaAttackParam& area = *data_.traits.areaAttack;

	DamageAreaParam param;
	// ターゲットがいればその位置、いなければ前方に置く
	Vector2 center = target_ ? *target_ : ForwardAreaPosition(pos, dir, area.offset, from, bulletManager->GetMapCheck());
	// ブレ: 置く位置を X・Z それぞれランダムでずらす(ずらした先が壁の向こうなら壁の手前で止める)
	if (data_.stats.spread > 0.0f) {
		auto& ctx = GameContext::GetInstance();
		const Vector2 shifted = {
			center.x + ctx.RandomFloat(-data_.stats.spread, data_.stats.spread),
			center.y + ctx.RandomFloat(-data_.stats.spread, data_.stats.spread)
		};
		center = StopBeforeWall(center, shifted, bulletManager->GetMapCheck());
	}
	// 複数置くとき: 狙う向きの横にずらす(壁の向こうには置かない)
	if (sideOffset != 0.0f) {
		center = StopBeforeWall(center, center + Vector2{ -dir.y, dir.x } * sideOffset, bulletManager->GetMapCheck());
	}
	param.circle = { area.radius * shotModifier_.sizeRate, center };
	param.team = from->GetTeam();
	param.damage = damage;
	param.delay = area.delay;
	param.duration = area.duration;
	param.hitInterval = area.hitInterval;
	param.showWarning = true;
	param.explodeOnActive = true;
	param.color = data_.bullet.color;
	// 弓なりに飛ぶ弾(銃口から。弾の大きさは弾の設定)
	if (area.lob) {
		const Vector2 start = ShootPosition(pos, dir, 0.0f);
		param.showLob = true;
		param.lobStart = { start.x, hasMuzzle_ ? muzzle_.y : kEnemyMuzzleHeight, start.y };
		param.lobHeight = area.lob->height;
		param.lobRadius = data_.bullet.radius;
	}
	param.source = data_.bullet.source;
	// 置いた範囲攻撃にも、弾の設定の状態異常の蓄積を乗せる
	param.statusStack = data_.bullet.traits.onHitEnemy.GetStatusStack();
	param.owner = from->GetLogName();
	damageAreaManager->AddArea(param, from->GetTeam());
}

Vector2 Weapon::ForwardAreaPosition(const Vector3& pos, const Vector2& dir, float offset, Character* from, const MapCheck* mapCheck) const {
	const Vector2 forward = ToXZ(pos) + dir * offset;
	// 撃ったキャラの中心から前方の位置までの間に壁があれば、壁の手前にする(壁の向こうに置かない)
	return StopBeforeWall(ToXZ(from->GetTransform().translate), forward, mapCheck);
}

Vector2 Weapon::StopBeforeWall(const Vector2& start, const Vector2& end, const MapCheck* mapCheck) {
	if (!mapCheck) { return end; }

	const float t = mapCheck->LineHitWall(start, end);
	if (t > 1.0f) { return end; }

	const Vector2 toEnd = end - start;
	const float distance = Length(toEnd);
	if (distance <= 0.0001f) { return start; }
	const float safe = (std::max)(distance * t - kAreaWallMargin, 0.0f);
	return start + toEnd / distance * safe;
}

void Weapon::SetChargeStartTimer() {
	// 回復開始までの時間
	reloadStartTimer_.Start(0.75f);
}

void Weapon::SpawnChargeEffect() {
	if (chargeEffect_) { return; }
	chargeEffect_ = std::make_unique<ChargeEffect>(data_.bullet.color);
}
