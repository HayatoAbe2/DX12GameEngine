#include "Object3d.hlsli"

// 文字の下にあるアウトライン用マスクを消す(Text.PS.hlslと同じ範囲に、r=0・g=1(UIで覆われた印)で出力する)
cbuffer TextParams : register(b0) {
    float32_t4 gOutlineColor;
    float32_t gOutlineWidth;
    float32_t3 gPadding;
};

Texture2D<float32_t> gAtlas : register(t0);
SamplerState gSampler : register(s0);

struct PixelShaderOutput {
    float32_t4 color : SV_TARGET0;
};

PixelShaderOutput main(VertexShaderOutput input) {
    PixelShaderOutput output;

    float32_t d = gAtlas.Sample(gSampler, input.texcoord);
    float32_t aa = max(fwidth(d) * 0.75f, 0.0005f);
    float32_t fillMask = smoothstep(0.5f - aa, 0.5f + aa, d);

    float32_t a;
    if (gOutlineWidth > 0.0f) {
        float32_t outerEdge = 0.5f - gOutlineWidth;
        float32_t outerMask = smoothstep(outerEdge - aa, outerEdge + aa, d);
        a = lerp(gOutlineColor.a, input.color.a, fillMask) * outerMask;
    } else {
        a = input.color.a * fillMask;
    }

    output.color = float32_t4(0.0f, 1.0f, 0.0f, a);
    return output;
}
