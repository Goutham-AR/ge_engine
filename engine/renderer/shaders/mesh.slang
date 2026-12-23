// Minimal forward mesh shader: vertex pulling from bindless storage buffers, per-object data from an object
// buffer, Lambert x texture x base colour with a small ambient term.
import bindless;

// Bindless storage buffers read as raw bytes, so the layouts below match the C++ structs exactly (a typed
// float3 member would be padded to 16 bytes under std430).
[[vk::binding(2, 0)]] ByteAddressBuffer g_buffers[];

// assets::MeshVertex: float3 position, float3 normal, float2 uv (32 bytes).
static const uint kVertexStride = 32;
// GpuObject in renderer.cc: float4x4 world (columns), float4 base_color, uint vertex_buffer, uint texture, pad (96 bytes).
static const uint kObjectStride = 96;

struct Object {
    float4x4 world;
    float4 base_color;
    uint vertex_buffer;
    uint texture;
};

Object load_object(uint buffer, uint index) {
    const uint at = index * kObjectStride;
    const ByteAddressBuffer b = g_buffers[buffer];
    Object o;
    // Stored column by column; float4x4(...) takes rows, hence the transpose.
    o.world = transpose(float4x4(asfloat(b.Load4(at)), asfloat(b.Load4(at + 16)), asfloat(b.Load4(at + 32)),
                                 asfloat(b.Load4(at + 48))));
    o.base_color = asfloat(b.Load4(at + 64));
    o.vertex_buffer = b.Load(at + 80);
    o.texture = b.Load(at + 84);
    return o;
}

// Matches PushConstants in renderer.cc (96 bytes).
struct PushConstants {
    float4x4 view_projection;
    float4 to_light;  // world space, normalized; w unused
    uint objects;
    uint sampler_id;
    uint object_index;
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
    const Object object = load_object(pc.objects, pc.object_index);
    const ByteAddressBuffer vertices = g_buffers[object.vertex_buffer];
    const uint at = vertex_id * kVertexStride;
    const float3 position = asfloat(vertices.Load3(at));
    const float3 normal = asfloat(vertices.Load3(at + 12));
    const float2 uv = asfloat(vertices.Load2(at + 24));
    VertexOutput output;
    output.position = mul(pc.view_projection, mul(object.world, float4(position, 1.0)));
    // Upper 3x3 of the world matrix: correct for uniform scale only (documented M4a limitation).
    output.normal = mul(object.world, float4(normal, 0.0)).xyz;
    output.uv = uv;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target {
    const Object object = load_object(pc.objects, pc.object_index);
    const float4 albedo = g_textures[object.texture].Sample(g_samplers[pc.sampler_id], input.uv) * object.base_color;
    const float lambert = max(dot(normalize(input.normal), pc.to_light.xyz), 0.0);
    return float4(albedo.rgb * (0.1 + 0.9 * lambert), albedo.a);
}
