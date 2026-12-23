// spinning_cube: vertex pulling from a bindless storage buffer, a bindless checker texture, Lambert lighting.
import bindless;

struct Vertex {
    float4 position;  // xyz, w unused
    float4 normal;    // xyz, w unused
    float4 uv;        // xy, zw unused
};

[[vk::binding(2, 0)]] StructuredBuffer<Vertex> g_vertices[];

// Matches PushConstants in main.cc (96 bytes).
struct PushConstants {
    float4x4 mvp;
    float4 to_light;  // object space, normalized; w unused
    uint vertex_buffer;
    uint texture;
    uint sampler_id;
    uint pad;
};
[[vk::push_constant]] PushConstants pc;

struct VertexOutput {
    float4 position : SV_Position;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

[shader("vertex")]
VertexOutput vertexMain(uint vertex_id: SV_VertexID) {
    const Vertex v = g_vertices[pc.vertex_buffer][vertex_id];
    VertexOutput output;
    output.position = mul(pc.mvp, float4(v.position.xyz, 1.0));
    output.normal = v.normal.xyz;
    output.uv = v.uv.xy;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target {
    const float3 albedo = g_textures[pc.texture].Sample(g_samplers[pc.sampler_id], input.uv).rgb;
    const float lambert = max(dot(normalize(input.normal), pc.to_light.xyz), 0.0);
    return float4(albedo * (0.15 + 0.85 * lambert), 1.0);
}
