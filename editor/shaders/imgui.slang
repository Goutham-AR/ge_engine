// Dear ImGui: vertex pulling of ImDrawVert from a bindless buffer, one bindless texture per draw.
import bindless;

[[vk::binding(2, 0)]] ByteAddressBuffer g_buffers[];

// ImDrawVert: float2 position, float2 uv, uint colour (R in the lowest byte), 20 bytes.
static const uint kVertexStride = 20;

// Matches PushConstants in imgui_renderer.cc (36 bytes).
struct PushConstants {
    float2 scale;      // points to clip space
    float2 translate;
    uint vertex_buffer;
    uint vertex_offset;  // added here: SV_VertexID does not include the draw call's own vertex offset in Slang
    uint texture;
    uint sampler_id;
    uint target_is_srgb;
};
[[vk::push_constant]] PushConstants pc;

struct VertexOutput {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};

float3 srgb_to_linear(float3 c) {
    return select(c <= 0.04045, c / 12.92, pow((c + 0.055) / 1.055, 2.4));
}

float3 linear_to_srgb(float3 c) {
    return select(c <= 0.0031308, c * 12.92, 1.055 * pow(c, 1.0 / 2.4) - 0.055);
}

[shader("vertex")]
VertexOutput vertexMain(uint vertex_id: SV_VertexID) {
    const ByteAddressBuffer vertices = g_buffers[pc.vertex_buffer];
    const uint at = (vertex_id + pc.vertex_offset) * kVertexStride;
    const uint color = vertices.Load(at + 16);
    VertexOutput output;
    output.position = float4(asfloat(vertices.Load2(at)) * pc.scale + pc.translate, 0.0, 1.0);
    output.uv = asfloat(vertices.Load2(at + 8));
    output.color = float4(color & 0xff, (color >> 8) & 0xff, (color >> 16) & 0xff, color >> 24) / 255.0;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target {
    const float4 texel = g_textures[pc.texture].Sample(g_samplers[pc.sampler_id], input.uv);
    // ImGui's colours are sRGB-encoded. An sRGB target encodes on write, so it needs linear values.
    const float3 color = srgb_to_linear(input.color.rgb) * texel.rgb;
    return float4(pc.target_is_srgb != 0 ? color : linear_to_srgb(color), input.color.a * texel.a);
}
