// Forward metallic-roughness shading with one directional light. All lighting is in linear space.
import bindless;

// Bindless storage buffers read as raw bytes, so the layouts below match the C++ structs exactly (a typed
// float3 member would be padded to 16 bytes under std430).
[[vk::binding(2, 0)]] ByteAddressBuffer g_buffers[];

// assets::MeshVertex: float3 position, float3 normal, float2 uv (32 bytes).
static const uint kVertexStride = 32;
// Renderer::GpuObject in renderer.hh: world, base color, two bindless indices and two material factors.
static const uint kObjectStride = 96;

struct Object {
    float4x4 world;
    float4 base_color;
    uint vertex_buffer;
    uint texture;
    float metallic;
    float roughness;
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
    o.metallic = asfloat(b.Load(at + 88));
    o.roughness = asfloat(b.Load(at + 92));
    return o;
}

// Matches PushConstants in renderer.cc (128 bytes).
struct PushConstants {
    float4x4 view_projection;
    float4 to_light;  // normalized world-space direction, intensity in w
    float4 camera_position;
    float4 light_color;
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
    float3 world_position : TEXCOORD1;
};

float3 safe_normalize(float3 v) {
    return v * rsqrt(max(dot(v, v), 1e-20));
}

// The cofactor matrix is det(M) * inverse(transpose(M)). Normalization removes the magnitude,
// but mirrored objects still need the determinant sign. Avoid dividing by a singular scale.
float3 world_normal(float4x4 world, float3 normal) {
    const float3x3 columns = transpose((float3x3)world);
    const float3 x = cross(columns[1], columns[2]);
    const float3 y = cross(columns[2], columns[0]);
    const float3 z = cross(columns[0], columns[1]);
    const float3 n = x * normal.x + y * normal.y + z * normal.z;
    return safe_normalize(dot(columns[0], x) < 0.0 ? -n : n);
}

[shader("vertex")]
VertexOutput vertexMain(uint vertex_id: SV_VertexID) {
    const Object object = load_object(pc.objects, pc.object_index);
    const ByteAddressBuffer vertices = g_buffers[object.vertex_buffer];
    const uint at = vertex_id * kVertexStride;
    const float3 position = asfloat(vertices.Load3(at));
    const float3 normal = asfloat(vertices.Load3(at + 12));
    const float2 uv = asfloat(vertices.Load2(at + 24));
    VertexOutput output;
    const float4 world_position = mul(object.world, float4(position, 1.0));
    output.position = mul(pc.view_projection, world_position);
    output.world_position = world_position.xyz;
    output.normal = world_normal(object.world, normal);
    output.uv = uv;
    return output;
}

static const float kPi = 3.14159265;

// GGX distribution and height-correlated Smith visibility (G / (4 * NoL * NoV)).
float ggx_distribution(float NoH, float alpha2) {
    const float d = (1.0 - NoH * NoH) + NoH * NoH * alpha2;
    return alpha2 / (kPi * d * d);
}

float smith_visibility(float NoL, float NoV, float alpha2) {
    const float v = NoL * sqrt(NoV * NoV * (1.0 - alpha2) + alpha2);
    const float l = NoV * sqrt(NoL * NoL * (1.0 - alpha2) + alpha2);
    return 0.5 / max(v + l, 1e-6);
}

float3 shade(float3 base_color, float metallic, float roughness, float3 n, float3 v) {
    const float3 l = pc.to_light.xyz;
    const float NoL = saturate(dot(n, l));
    const float NoV = saturate(dot(n, v));
    const float3 f0 = lerp(float3(0.04), base_color, metallic);
    const float3 diffuse_color = base_color * (1.0 - metallic);
    // Constant fill until environment lighting is available.
    const float3 ambient = 0.08 * diffuse_color + 0.04 * f0;
    if (NoL <= 0.0 || NoV <= 0.0) return ambient;

    const float3 h = safe_normalize(v + l);
    const float NoH = saturate(dot(n, h));
    const float VoH = saturate(dot(v, h));
    const float alpha = max(roughness * roughness, 0.0025);  // finite highlight at roughness zero
    const float alpha2 = alpha * alpha;
    const float3 fresnel = f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0);
    const float3 specular = fresnel * ggx_distribution(NoH, alpha2) * smith_visibility(NoL, NoV, alpha2);
    const float3 diffuse = (1.0 - fresnel) * diffuse_color / kPi;
    return ambient + (diffuse + specular) * pc.light_color.rgb * (pc.to_light.w * NoL);
}

[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target {
    const Object object = load_object(pc.objects, pc.object_index);
    const float4 albedo = g_textures[object.texture].Sample(g_samplers[pc.sampler_id], input.uv) * object.base_color;
    const float3 v = safe_normalize(pc.camera_position.xyz - input.world_position);
    const float3 n = safe_normalize(input.normal);
    return float4(shade(albedo.rgb, object.metallic, object.roughness, n, v), albedo.a);
}
