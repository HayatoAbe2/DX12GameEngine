#include "Particle.hlsli"

// パーティクルの下にあるアウトラインを出さないよう、アウトライン用マスクに「覆われている」印を付ける
// r=0(アウトラインをかけない)、g=1(上に何かが描かれている印)を、パーティクルの不透明度でブレンドして出力する
// (Particle.PS.hlslと同じ範囲・同じ不透明度で描画する)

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

Texture2D<float32_t4> gTexture : register(t0);
SamplerState gSampler : register(s0);

ConstantBuffer<Material> gMaterial : register(b0);

struct PixelShaderOutput
{
    float32_t4 color : SV_TARGET0;
};

// 不透明度を何倍して印にするか(ふちの薄い部分でもアウトラインが透けて見えないように強める)
static const float32_t kCoverScale = 2.0f;

PixelShaderOutput main(VertexShaderOutput input)
{
    PixelShaderOutput output;

    float32_t alpha = gMaterial.color.a * input.color.a;
    if (gMaterial.useTexture != 0)
    {
        float32_t4 transformedUV = mul(float32_t4(input.texcoord, 0.0f, 1.0f), gMaterial.uvTransform);
        alpha *= gTexture.Sample(gSampler, transformedUV.xy).a;
    }

    // ほぼ見えない部分は印を付けない
    if (alpha < 0.01f)
    {
        discard;
    }

    output.color = float32_t4(0.0f, 1.0f, 0.0f, saturate(alpha * kCoverScale));
    return output;
}
