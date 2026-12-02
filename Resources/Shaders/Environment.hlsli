// ダンジョンの雰囲気(霧・キャラクター用ライト)
// C++側の EnvironmentSettings (LightsForGPU.h) と並びを合わせること

struct Environment
{
    float32_t4 fogNearColor;        // 薄い霧の色(青)
    float32_t4 fogFarColor;         // 濃い霧の色(紫)

    float32_t3 fogCenter;           // 霧の基準点(プレイヤー)
    float32_t fogStart;             // 霧がかかり始める距離

    float32_t fogEnd;               // 霧が最も濃くなる距離
    float32_t fogMaxDensity;        // 霧の最大濃度(0～1)
    float32_t heightFogTop;         // この高さより下は霧に沈む
    float32_t heightFogBottom;      // この高さで霧が最大

    float32_t4 characterAmbient;    // キャラクターの環境光(rgb)
    float32_t4 rimColor;            // キャラクターの輪郭光(rgb, w:強さ)

    float32_t rimPower;             // 輪郭光の鋭さ
    float32_t characterLightScale;  // キャラクターに当たるライトの倍率
    float32_t characterFogScale;    // キャラクターへの距離霧のかかり具合
    float32_t noiseStrength;        // 霧のムラの強さ

    float32_t time;                 // 経過時間(秒)
    float32_t noiseScale;           // 霧のムラの細かさ
    float32_t noiseSpeed;           // 霧の流れる速さ
    int32_t enabled;                // 0なら霧などを使わない
};

// マテリアルのライティンググループ(C++の LightingGroup と合わせる)
static const int32_t kLightingGroupEnvironment = 0;
static const int32_t kLightingGroupCharacter = 1;

// ---- ノイズ ----
float32_t EnvHash(float32_t2 p)
{
    p = frac(p * float32_t2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}

float32_t EnvValueNoise(float32_t2 p)
{
    float32_t2 i = floor(p);
    float32_t2 f = frac(p);
    float32_t2 u = f * f * (3.0f - 2.0f * f);
    float32_t a = EnvHash(i);
    float32_t b = EnvHash(i + float32_t2(1.0f, 0.0f));
    float32_t c = EnvHash(i + float32_t2(0.0f, 1.0f));
    float32_t d = EnvHash(i + float32_t2(1.0f, 1.0f));
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

// 0～1のゆらぐ霧ノイズ(2方向に流して重ねる)
float32_t EnvFogNoise(Environment env, float32_t2 p)
{
    float32_t t = env.time * env.noiseSpeed;
    float32_t n = 0.0f;
    n += EnvValueNoise(p + float32_t2(t, t * 0.4f)) * 0.55f;
    n += EnvValueNoise(p * 2.1f + float32_t2(-t * 0.7f, t * 0.5f)) * 0.30f;
    n += EnvValueNoise(p * 4.3f + float32_t2(t * 0.3f, -t)) * 0.15f;
    return n;
}

// 霧の色(濃さで青→紫に変わる)
float32_t3 EnvFogColor(Environment env, float32_t amount, float32_t noise)
{
    float32_t3 color = lerp(env.fogNearColor.rgb, env.fogFarColor.rgb, saturate(amount));
    // ムラで明るさを揺らす
    return color * (1.0f + (noise - 0.5f) * env.noiseStrength);
}

// 霧をかける
float32_t3 EnvApplyFog(Environment env, float32_t3 color, float32_t3 worldPosition, bool isCharacter)
{
    if (env.enabled == 0)
    {
        return color;
    }

    // プレイヤーからの水平距離
    float32_t dist = length(worldPosition.xz - env.fogCenter.xz);
    float32_t distanceFog = saturate((dist - env.fogStart) / max(env.fogEnd - env.fogStart, 0.001f));
    if (isCharacter)
    {
        distanceFog *= env.characterFogScale;
    }

    // 床より下(穴の底や落下中)は霧に沈む
    float32_t heightFog = saturate((env.heightFogTop - worldPosition.y) / max(env.heightFogTop - env.heightFogBottom, 0.001f));

    float32_t noise = EnvFogNoise(env, worldPosition.xz * env.noiseScale);
    float32_t amount = 1.0f - (1.0f - distanceFog) * (1.0f - heightFog);
    amount *= lerp(1.0f - env.noiseStrength * 0.5f, 1.0f, noise);
    amount = saturate(amount) * env.fogMaxDensity;
    amount = max(amount, heightFog); // 下は完全に見えなくなる

    return lerp(color, EnvFogColor(env, amount, noise), amount);
}

// キャラクター用のライト(環境が暗くてもキャラクターが見えるように)
float32_t3 EnvCharacterLighting(Environment env, float32_t3 lighting, float32_t3 normal, float32_t3 toEye)
{
    if (env.enabled == 0)
    {
        return lighting;
    }
    float32_t rim = pow(1.0f - saturate(dot(normal, toEye)), env.rimPower);
    return lighting * env.characterLightScale + env.characterAmbient.rgb + env.rimColor.rgb * env.rimColor.w * rim;
}
