#include "RenderContext.h"
#include "Engine/Contexts/GameContext/GameContext.h"
#include "Engine/SceneObject/LightManager/LightManager.h"

RenderContext::RenderContext(Renderer* renderer, LightManager* lightManager) :
	renderer_(renderer),
	lightManager_(lightManager) {
}

void RenderContext::DrawModel(Model* model, BlendMode blendMode, ShaderHandle shader) {
	renderer_->DrawModel(model, lightManager_, blendMode, shader);
}

void RenderContext::DrawSprite(Sprite* sprite, BlendMode blendMode) {
	renderer_->DrawSprite(sprite, blendMode);
}

void RenderContext::DrawString(const std::string& utf8, const Vector2& pos, const TextStyle& style) {
	renderer_->DrawString(utf8, pos, style);
}

Vector2 RenderContext::MeasureString(const std::string& utf8, const TextStyle& style) {
	return renderer_->MeasureString(utf8, style);
}

void RenderContext::DrawInstancedModel(InstancedModel* instancedModel, BlendMode blendMode, ShaderHandle shader) {
	renderer_->DrawModelInstance(instancedModel, lightManager_, blendMode, shader);
}

void RenderContext::DrawParticle(ParticleSystem* particleSystem, BlendMode blendMode) {
	renderer_->DrawParticles(particleSystem, blendMode);
}
void RenderContext::DrawGPUParticle(ParticleSystem* particleSystem, BlendMode blendMode) {
	renderer_->DrawGPUParticle(particleSystem, blendMode);
}

void RenderContext::DrawPrimitive(Primitive* primitive, BlendMode blendMode) {
	renderer_->DrawPrimitive(primitive, blendMode);
}

void RenderContext::DrawSkybox(Texture* skybox) {
	renderer_->DrawSkybox(skybox, lightManager_);
}
