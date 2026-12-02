#pragma once
#include "Engine/SceneObject/Transform.h"
#include "Engine/Math/MathUtils.h"

/// <summary>
/// CPUパーティクル
/// </summary>
struct Particle {
    Transform transform;
    Vector3 velocity;
    Vector4 color;
    int lifeTime;
    bool alive = false;

    int maxLifeTime = 0;            // 0ならシステムの寿命を使う
    Vector3 acceleration = {};      // 毎フレーム速度に足す(重力など)
    float drag = 1.0f;              // 毎フレーム速度にかける(1で減速なし)
    float endScale = 1.0f;          // 消える直前の大きさの倍率(1で変化なし)
    int fadeIn = 0;                 // 出てから濃くなりきるまでのフレーム数(0ですぐ)
};

/// <summary>
/// パーティクル1つ分の発生設定
/// </summary>
struct ParticleEmitParam {
    Transform transform;
    Vector3 velocity = {};          // 1フレームあたりの移動量
    Vector4 color = { 1.0f,1.0f,1.0f,1.0f };
    int lifeTime = 0;               // フレーム数。0ならシステムの寿命を使う
    Vector3 acceleration = {};
    float drag = 1.0f;
    float endScale = 1.0f;
    int fadeIn = 0;
};

/// <summary>
/// GPUパーティクル
/// </summary>
struct GPUParticle {
    Vector3 scale;
    Vector3 translate;
    float lifeTime;
    Vector3 velocity;
    float currentTime;
    Vector4 color;
};

struct PerView {
    Matrix4x4 viewProjection;
    Matrix4x4 billboardMatrix;
};

struct PerFrame {
    float time;
    float deltaTime;
};

struct EmitterSphere {
    Vector3 translate;
    float radius;
    uint32_t count;
    float frequency;
    float frequencyTime;
    uint32_t emit;
};