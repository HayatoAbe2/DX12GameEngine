#include "HitStop.h"
#include <algorithm>

void HitStop::Request(float seconds) {
	remaining_ = (std::max)(remaining_, seconds);
}

bool HitStop::Update(float deltaTime) {
	if (remaining_ <= 0.0f) { return false; }
	remaining_ -= deltaTime;
	return true;
}
