#include "Object3d.hlsli"

struct Material {
    float32_t4 color;
    int32_t enableLighting;
    int32_t lightingGroup;
    float32_t4x4 uvTransform;
    int32_t useTexture;
    float32_t shininess;
    int32_t useEnvironmentMap;
    float32_t environmentIntensity;
};

Texture2D<float32_t4> gTexture : register(t0);
SamplerState gSampler : register(s0);

ConstantBuffer<Material> gMaterial : register(b0);

struct PixelShaderOutput {
    float32_t4 color : SV_TARGET0;
};

// アウトライン用マスク(r=1の部分がアウトライン適用)
// 加算で描くので g(先に描いたパーティクルやUIで覆われた印)はそのまま残る
// 通常描画(Object3d.PS.hlsl / Instance.PS.hlsl)で見えない部分はdiscardして、マスクにも深度にも書かない
PixelShaderOutput main(VertexShaderOutput input) {
    PixelShaderOutput output;

    float32_t alpha = gMaterial.color.a * input.color.a;
    if (gMaterial.useTexture != 0) {
        float32_t4 transformedUV = mul(float32_t4(input.texcoord, 0.0f, 1.0f), gMaterial.uvTransform);
        float32_t textureAlpha = gTexture.Sample(gSampler, transformedUV.xy).a;
        if (textureAlpha < 0.1f) {
            discard;
        }
        alpha *= textureAlpha;
    }

    // 透明(または消えかけ)のものにはアウトラインをかけない
    if (alpha < 0.01f) {
        discard;
    }

    output.color = float32_t4(1.0f, 0.0f, 0.0f, 1.0f);
    return output;
}
