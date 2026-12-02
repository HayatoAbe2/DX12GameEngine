#include "skybox.hlsli"
#include "Environment.hlsli"

struct Material
{
    float32_t4 color;
    int32_t enableLighting;
    float32_t4x4 uvTransform;
    int32_t useTexture;
    float32_t shininess;
    int32_t useEnvironmentMap;
    float32_t environmentIntensity;
};

// ライトの定数バッファの末尾にある霧の設定だけ使う
struct DirectionalLight
{
    float32_t4 color;
    float32_t3 direction;
    float intensity;
};

struct PointLight
{
    float32_t4 color;
    float32_t3 position;
    float intensity;
    float radius;
    float decay;
};

struct SpotLight
{
    float32_t4 color;
    float32_t3 position;
    float32_t intensity;
    float32_t3 direction;
    float32_t distance;
    float32_t decay;
    float32_t cosAngle;
    float32_t cosFalloffStart;
};

struct Light
{
    DirectionalLight directionalLight;
    PointLight pointLights[32];
    SpotLight spotLights[16];
    Environment environment;
};

TextureCube<float32_t4> gTexture : register(t0);
SamplerState gSampler : register(s0);
ConstantBuffer<Material> gMaterial : register(b0);
ConstantBuffer<Light> gLight : register(b1);

struct PixelShaderOutput
{
    float32_t4 color : SV_TARGET0;
};

PixelShaderOutput main(VertexShaderOutput input)
{
    PixelShaderOutput output;
    Environment env = gLight.environment;

    if (env.enabled == 0)
    {
        // 通常のSkybox
        float32_t4 textureColor = gTexture.Sample(gSampler, input.texcoord);
        output.color = textureColor * gMaterial.color;
        return output;
    }

    // ---- ダンジョンの背景(どこまでも続く霧) ----
    float32_t3 dir = normalize(input.texcoord);

    // 下向きほど深い(暗い)
    float32_t depth = saturate(-dir.y);

    // 視線を下の平面に投影して、床の下を霧が流れているように見せる
    float32_t2 planeUV = dir.xz / max(abs(dir.y), 0.15f);
    float32_t noise = EnvFogNoise(env, planeUV * 1.5f);
    float32_t noise2 = EnvFogNoise(env, planeUV * 0.6f + 17.0f);

    // 濃い霧の色を基準に、ムラで青と紫を混ぜる
    float32_t3 color = EnvFogColor(env, env.fogMaxDensity, noise);
    color = lerp(color, env.fogNearColor.rgb, saturate(noise2 - 0.35f) * 0.6f);

    // 深いところは暗く沈める
    color *= lerp(1.0f, 0.35f, depth * depth);

    output.color = float32_t4(color, 1.0f);
    return output;
}
