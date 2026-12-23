// hello_triangle: vertices are pulled from a bindless storage buffer whose index arrives in push constants.
import bindless;

struct Vertex {
    float4 position;  // already in clip space
    float4 color;
};

[[vk::binding(2, 0)]] StructuredBuffer<Vertex> g_vertices[];

struct PushConstants {
    uint vertex_buffer;
};
[[vk::push_constant]] PushConstants pc;

struct VertexOutput {
    float4 position : SV_Position;
    float4 color : COLOR0;
};

[shader("vertex")]
VertexOutput vertexMain(uint vertex_id: SV_VertexID) {
    const Vertex v = g_vertices[pc.vertex_buffer][vertex_id];
    VertexOutput output;
    output.position = v.position;
    output.color = v.color;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target {
    return input.color;
}
