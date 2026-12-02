#include "Object3d.hlsli"

// 文字列描画(SDFアトラス)。頂点カラー=文字の色
cbuffer TextParams : register(b0) {
    float32_t4 gOutlineColor;
    float32_t gOutlineWidth; // SDFの値(0〜1)に換算した縁取りの太さ。0なら縁取りなし
    float32_t3 gPadding;
};

Texture2D<float32_t> gAtlas : register(t0);
SamplerState gSampler : register(s0);

struct PixelShaderOutput {
    float32_t4 color : SV_TARGET0;
};

PixelShaderOutput main(VertexShaderOutput input) {
    PixelShaderOutput output;

    // 0.5が文字の輪郭。大きいほど文字の内側
    float32_t d = gAtlas.Sample(gSampler, input.texcoord);
    // 拡大縮小しても輪郭のにじみが1px程度になるようにする
    float32_t aa = max(fwidth(d) * 0.75f, 0.0005f);

    float32_t fillMask = smoothstep(0.5f - aa, 0.5f + aa, d);

    if (gOutlineWidth > 0.0f) {
        float32_t outerEdge = 0.5f - gOutlineWidth;
        float32_t outerMask = smoothstep(outerEdge - aa, outerEdge + aa, d);
        float32_t3 rgb = lerp(gOutlineColor.rgb, input.color.rgb, fillMask);
        float32_t a = lerp(gOutlineColor.a, input.color.a, fillMask);
        output.color = float32_t4(rgb, a * outerMask);
    } else {
        output.color = float32_t4(input.color.rgb, input.color.a * fillMask);
    }

    return output;
}
