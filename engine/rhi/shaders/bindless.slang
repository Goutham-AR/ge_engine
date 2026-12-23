// The engine's global bindless table (descriptor set 0), shared by every pipeline. Import it with `import bindless;`.
//
// Conventions:
// - Textures and samplers are indexed by the values Device::bindless_index() returns, passed in push constants.
// - Storage buffers are declared per shader, since their element type differs:
//       [[vk::binding(2, 0)]] StructuredBuffer<T> g_<name>[];
// - Push constants are one `[[vk::push_constant]]` struct per shader, at most 128 bytes (kMaxPushConstantBytes).
// - Wrap indices that can differ within a draw in NonUniformResourceIndex().
module bindless;

[[vk::binding(0, 0)]] public Texture2D g_textures[];
[[vk::binding(1, 0)]] public SamplerState g_samplers[];
