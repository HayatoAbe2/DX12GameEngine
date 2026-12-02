#include "CharacterStun.h"
#include "Objects/Character/Character.h"

bool CharacterStun::Update(Character* self) {
	timer_.Update();

	if (timer_.GetState() == TimerState::Finished) {
		self->OnStunEnd();
		return true;
	}

	auto& ctx = GameContext::GetInstance();

	// ノックバック
	float length = Length(velocity_) * ctx.GetDeltatime();
	float x = timer_.GetRemaining() / time_;
	length *= x * x;
	if (length < 0) { length = 0; }
	velocity_ = Normalize(velocity_) * length;

	// 速度をもとに移動
	self->MovePos(velocity_);
	Transform t = self->GetTransform();
	t.scale = { 1,1,1 };
	self->SetTransform(t);

	return false;
}
