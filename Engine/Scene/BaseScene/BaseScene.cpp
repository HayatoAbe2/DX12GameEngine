#include "BaseScene.h"

void BaseScene::Draw() {
	DrawOpaqueObjects();
	DrawTransparentObjects();
}

void BaseScene::DrawOpaqueObjects() {
	auto& render = GameContext::GetInstance().Render();

	for (auto& object : sceneObjects_) {
		if (auto* model = dynamic_cast<Model*>(object.get())) {
			render.DrawModel(model);
		} else if (auto* model = dynamic_cast<InstancedModel*>(object.get())) {
			render.DrawInstancedModel(model);
		}
	}
}

void BaseScene::DrawTransparentObjects() {
	auto& render = GameContext::GetInstance().Render();

	for (auto& object : sceneObjects_) {
		if (auto* sprite = dynamic_cast<Sprite*>(object.get())) {
			render.DrawSprite(sprite);
		}
	}
}

void BaseScene::DrawOutline() {
	auto& render = GameContext::GetInstance().Render();

	for (auto& object : sceneObjects_) {
		if (auto* model = dynamic_cast<Model*>(object.get())) {
			render.DrawModel(model);
		} else if (auto* model = dynamic_cast<InstancedModel*>(object.get())) {
			render.DrawInstancedModel(model);
		}
	}
}