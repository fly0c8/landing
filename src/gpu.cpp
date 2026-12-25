#include "gpu.h"
#include <algorithm>
#include <cstdio>
#include <webgpu/webgpu.h>

namespace gpu {
namespace {
const char* SHADER = R"(
struct Screen { size: vec2f };
@group(0) @binding(0) var<uniform> screen: Screen;
@group(0) @binding(1) var smooth_: sampler;
@group(0) @binding(2) var images: texture_2d_array<f32>;
@group(0) @binding(3) var glyphs: texture_2d<f32>;
@group(0) @binding(4) var logo: texture_2d<f32>;
@group(0) @binding(5) var news: texture_2d<f32>;

struct In {
  @location(0) rect: vec4f, @location(1) uv: vec4f, @location(2) colour: vec4f, @location(3) clip: vec4f, @location(4) p: vec4f,
};
struct V {
  @builtin(position) pos: vec4f,
  @location(0) uv: vec2f,
  @location(1) @interpolate(flat) colour: vec4f,
  @location(2) @interpolate(flat) clip: vec4f,
  @location(3) @interpolate(flat) p: vec4f,
};

@vertex fn vs(@builtin(vertex_index) i: u32, in: In) -> V {
  let c = vec2f(f32(i & 1u), f32(i >> 1u));
  let at = (in.rect.xy + c * in.rect.zw) / screen.size;
  return V(vec4f(at.x * 2 - 1, 1 - at.y * 2, 0, 1), in.uv.xy + c * in.uv.zw, in.colour, in.clip, in.p);
}

// Distance to a box with round corners: negative inside
fn box(p: vec2f, b: vec4f, r: f32) -> f32 {
  let q = abs(p - b.xy - b.zw / 2) - b.zw / 2 + r;
  return length(max(q, vec2f(0))) + min(max(q.x, q.y), 0) - r;
}
fn cover(d: f32) -> f32 { return clamp(0.5 - d, 0, 1); }

@fragment fn fs(v: V) -> @location(0) vec4f {
  // sampled before any branch, because the mip level depends on the neighbouring pixels
  let picture = textureSampleBias(images, smooth_, v.uv, u32(v.p.z), -0.5);
  let texel = vec2i(floor(v.uv));
  let d = box(v.pos.xy, v.clip, v.p.y);
  var c = v.colour;
  switch u32(v.p.x) {
    case 1u: { c = vec4f(picture.rgb, 1) * vec4f(1, 1, 1, v.colour.a); }
    case 2u: { c.a *= textureLoad(glyphs, texel, 0).r; }
    case 3u: { c = textureLoad(logo, texel, 0); }
    case 4u: {
      let size = vec2i(textureDimensions(news));
      if (texel.x < 0 || texel.x >= size.x || texel.y < 0 || texel.y >= size.y) { discard; }
      c = textureLoad(news, texel, 0);
    }
    case 5u: { c.a *= cover(d - v.p.w) * (1 - cover(d - v.p.z)); return vec4f(c.rgb * c.a, c.a); }
    case 6u: { c.a *= 1 - smoothstep(-v.p.w, v.p.w, d - v.p.z); return vec4f(c.rgb * c.a, c.a); }
    default: {}
  }
  c.a *= cover(d);
  return vec4f(c.rgb * c.a, c.a);
}
)";

constexpr int MIPS = 8;
WGPUInstance instance; WGPUAdapter adapter; WGPUDevice device; WGPUQueue queue; WGPUSurface surface;
WGPUTextureFormat format; WGPURenderPipeline pipeline; WGPUBindGroupLayout layout; WGPUBindGroup group;
WGPUSampler sampler; WGPUBuffer screen, vertices; size_t capacity = 0;
struct Texture { WGPUTexture texture = nullptr; WGPUTextureView view = nullptr; int w = 0, h = 0; } pictures, glyphSheet, logoPixels, newsPixels;
int width = 0, height = 0;
const char* selector; void (*onReady)(bool); void (*onLost)();

Texture make(int w, int h, WGPUTextureFormat f, int layers = 1, int mips = 1) {
  WGPUTextureDescriptor d{};
  d.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst; d.dimension = WGPUTextureDimension_2D;
  d.size = {uint32_t(w), uint32_t(h), uint32_t(layers)}; d.format = f; d.mipLevelCount = uint32_t(mips); d.sampleCount = 1;
  Texture t; t.w = w; t.h = h; t.texture = wgpuDeviceCreateTexture(device, &d);
  WGPUTextureViewDescriptor v{};
  v.format = f; v.dimension = layers > 1 ? WGPUTextureViewDimension_2DArray : WGPUTextureViewDimension_2D;
  v.mipLevelCount = uint32_t(mips); v.arrayLayerCount = uint32_t(layers);
  t.view = wgpuTextureCreateView(t.texture, &v);
  return t;
}
void write(const Texture& t, const uint8_t* data, int w, int h, int bytes, int layer = 0, int mip = 0) {
  WGPUImageCopyTexture to{}; to.texture = t.texture; to.mipLevel = uint32_t(mip); to.origin = {0, 0, uint32_t(layer)};
  WGPUTextureDataLayout from{}; from.bytesPerRow = uint32_t(w * bytes); from.rowsPerImage = uint32_t(h);
  const WGPUExtent3D size{uint32_t(w), uint32_t(h), 1};
  wgpuQueueWriteTexture(queue, &to, data, size_t(w) * h * bytes, &from, &size);
}
// Uploads a whole picture, with a new texture when its size has changed
void replace(Texture& t, const uint8_t* data, int w, int h, WGPUTextureFormat f, int bytes) {
  if (t.w != w || t.h != h) {
    if (t.texture) { wgpuTextureViewRelease(t.view); wgpuTextureDestroy(t.texture); wgpuTextureRelease(t.texture); }
    t = make(w, h, f);
    if (group) { wgpuBindGroupRelease(group); group = nullptr; }
  }
  write(t, data, w, h, bytes);
}

void createPipeline() {
  WGPUShaderModuleWGSLDescriptor code{}; code.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor; code.code = SHADER;
  WGPUShaderModuleDescriptor md{}; md.nextInChain = &code.chain;
  WGPUShaderModule module = wgpuDeviceCreateShaderModule(device, &md);

  WGPUBindGroupLayoutEntry e[6]{};
  e[0].binding = 0; e[0].visibility = WGPUShaderStage_Vertex; e[0].buffer.type = WGPUBufferBindingType_Uniform;
  e[1].binding = 1; e[1].visibility = WGPUShaderStage_Fragment; e[1].sampler.type = WGPUSamplerBindingType_Filtering;
  for (int i = 2; i < 6; i++) {
    e[i].binding = uint32_t(i); e[i].visibility = WGPUShaderStage_Fragment; e[i].texture.sampleType = WGPUTextureSampleType_Float;
    e[i].texture.viewDimension = i == 2 ? WGPUTextureViewDimension_2DArray : WGPUTextureViewDimension_2D;
  }
  WGPUBindGroupLayoutDescriptor ld{}; ld.entryCount = 6; ld.entries = e;
  layout = wgpuDeviceCreateBindGroupLayout(device, &ld);
  WGPUPipelineLayoutDescriptor pd{}; pd.bindGroupLayoutCount = 1; pd.bindGroupLayouts = &layout;
  WGPUPipelineLayout pl = wgpuDeviceCreatePipelineLayout(device, &pd);

  static_assert(sizeof(Instance) == 80);
  WGPUVertexAttribute at[5]{};
  for (uint32_t i = 0; i < 5; i++) { at[i].format = WGPUVertexFormat_Float32x4; at[i].offset = i * 16; at[i].shaderLocation = i; }
  WGPUVertexBufferLayout vb{}; vb.arrayStride = sizeof(Instance); vb.stepMode = WGPUVertexStepMode_Instance; vb.attributeCount = 5; vb.attributes = at;
  WGPUBlendState blend{};
  blend.color = {WGPUBlendOperation_Add, WGPUBlendFactor_One, WGPUBlendFactor_OneMinusSrcAlpha};
  blend.alpha = blend.color;
  WGPUColorTargetState target{}; target.format = format; target.blend = &blend; target.writeMask = WGPUColorWriteMask_All;
  WGPUFragmentState fs{}; fs.module = module; fs.entryPoint = "fs"; fs.targetCount = 1; fs.targets = &target;
  WGPURenderPipelineDescriptor d{};
  d.layout = pl; d.vertex.module = module; d.vertex.entryPoint = "vs"; d.vertex.bufferCount = 1; d.vertex.buffers = &vb;
  d.primitive.topology = WGPUPrimitiveTopology_TriangleStrip; d.multisample.count = 1; d.multisample.mask = ~0u; d.fragment = &fs;
  pipeline = wgpuDeviceCreateRenderPipeline(device, &d);
  wgpuPipelineLayoutRelease(pl); wgpuShaderModuleRelease(module);

  WGPUSamplerDescriptor sd{};
  sd.addressModeU = sd.addressModeV = sd.addressModeW = WGPUAddressMode_ClampToEdge;
  sd.magFilter = sd.minFilter = WGPUFilterMode_Linear; sd.mipmapFilter = WGPUMipmapFilterMode_Linear; sd.lodMaxClamp = 32; sd.maxAnisotropy = 1;
  sampler = wgpuDeviceCreateSampler(device, &sd);
  WGPUBufferDescriptor bd{}; bd.size = 16; bd.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
  screen = wgpuDeviceCreateBuffer(device, &bd);

  pictures = make(IMAGE_W, IMAGE_H, WGPUTextureFormat_RGBA8Unorm, IMAGES, MIPS);
  const uint8_t none[4] = {};
  replace(glyphSheet, none, 1, 1, WGPUTextureFormat_R8Unorm, 1);
  replace(logoPixels, none, 1, 1, WGPUTextureFormat_RGBA8Unorm, 4);
  replace(newsPixels, none, 1, 1, WGPUTextureFormat_RGBA8Unorm, 4);
}

void bind() {
  WGPUBindGroupEntry e[6]{};
  for (uint32_t i = 0; i < 6; i++) e[i].binding = i;
  e[0].buffer = screen; e[0].size = 16; e[1].sampler = sampler; e[2].textureView = pictures.view;
  e[3].textureView = glyphSheet.view; e[4].textureView = logoPixels.view; e[5].textureView = newsPixels.view;
  WGPUBindGroupDescriptor d{}; d.layout = layout; d.entryCount = 6; d.entries = e;
  group = wgpuDeviceCreateBindGroup(device, &d);
}

void gotDevice(WGPURequestDeviceStatus status, WGPUDevice d, const char*, void*) {
  if (status != WGPURequestDeviceStatus_Success) { onReady(false); return; }
  device = d; queue = wgpuDeviceGetQueue(device);
  wgpuDeviceSetUncapturedErrorCallback(device, [](WGPUErrorType, const char* message, void*) { std::fprintf(stderr, "WebGPU: %s\n", message); }, nullptr);
  WGPUSurfaceDescriptorFromCanvasHTMLSelector canvas{};
  canvas.chain.sType = WGPUSType_SurfaceDescriptorFromCanvasHTMLSelector; canvas.selector = selector;
  WGPUSurfaceDescriptor sd{}; sd.nextInChain = &canvas.chain;
  surface = wgpuInstanceCreateSurface(instance, &sd);
  if (!surface) { onReady(false); return; }
  format = wgpuSurfaceGetPreferredFormat(surface, adapter);
  createPipeline();
  onReady(true);
}
void gotAdapter(WGPURequestAdapterStatus status, WGPUAdapter a, const char*, void*) {
  if (status != WGPURequestAdapterStatus_Success) { onReady(false); return; }
  adapter = a;
  WGPUDeviceDescriptor d{};
  d.deviceLostCallback = [](WGPUDeviceLostReason, const char*, void*) { onLost(); };
  wgpuAdapterRequestDevice(adapter, &d, gotDevice, nullptr);
}
}

void start(const char* canvas, void (*ready)(bool), void (*lost)()) {
  selector = canvas; onReady = ready; onLost = lost;
  instance = wgpuCreateInstance(nullptr);
  WGPURequestAdapterOptions o{}; o.powerPreference = WGPUPowerPreference_LowPower;
  wgpuInstanceRequestAdapter(instance, &o, gotAdapter, nullptr);
}

void image(int index, const uint8_t* rgba) {
  write(pictures, rgba, IMAGE_W, IMAGE_H, 4, index);
  std::vector<uint8_t> big(rgba, rgba + size_t(IMAGE_W) * IMAGE_H * 4), small;
  for (int m = 1, w = IMAGE_W, h = IMAGE_H; m < MIPS; m++) { // each smaller version averages 2×2 pixels
    const int nw = w / 2, nh = h / 2;
    small.resize(size_t(nw) * nh * 4);
    for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) for (int c = 0; c < 4; c++) {
      const uint8_t* p = &big[(size_t(y) * 2 * w + x * 2) * 4 + c];
      small[(size_t(y) * nw + x) * 4 + c] = uint8_t((p[0] + p[4] + p[w * 4] + p[w * 4 + 4] + 2) / 4);
    }
    write(pictures, small.data(), nw, nh, 4, index, m);
    big.swap(small); w = nw; h = nh;
  }
}
void glyphs(const uint8_t* a, int size) { replace(glyphSheet, a, size, size, WGPUTextureFormat_R8Unorm, 1); }
void logo(const uint8_t* p, int w, int h) { replace(logoPixels, p, w, h, WGPUTextureFormat_RGBA8Unorm, 4); }
void news(const uint8_t* p, int w, int h) { replace(newsPixels, p, w, h, WGPUTextureFormat_RGBA8Unorm, 4); }

void draw(const std::vector<Instance>& items, int w, int h) {
  if (w < 1 || h < 1 || items.empty()) return;
  if (w != width || h != height) {
    width = w; height = h;
    WGPUSurfaceConfiguration c{};
    c.device = device; c.format = format; c.usage = WGPUTextureUsage_RenderAttachment; c.alphaMode = WGPUCompositeAlphaMode_Opaque;
    c.width = uint32_t(w); c.height = uint32_t(h); c.presentMode = WGPUPresentMode_Fifo;
    wgpuSurfaceConfigure(surface, &c);
    const float size[4] = {float(w), float(h)};
    wgpuQueueWriteBuffer(queue, screen, 0, size, sizeof size);
  }
  if (items.size() > capacity) {
    if (vertices) { wgpuBufferDestroy(vertices); wgpuBufferRelease(vertices); }
    capacity = std::max<size_t>(1024, items.size() * 2);
    WGPUBufferDescriptor d{}; d.size = capacity * sizeof(Instance); d.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
    vertices = wgpuDeviceCreateBuffer(device, &d);
  }
  wgpuQueueWriteBuffer(queue, vertices, 0, items.data(), items.size() * sizeof(Instance));
  if (!group) bind();

  WGPUSurfaceTexture target{};
  wgpuSurfaceGetCurrentTexture(surface, &target);
  if (!target.texture) return;
  WGPUTextureView view = wgpuTextureCreateView(target.texture, nullptr);
  WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, nullptr);
  WGPURenderPassColorAttachment ca{};
  ca.view = view; ca.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED; ca.loadOp = WGPULoadOp_Clear; ca.storeOp = WGPUStoreOp_Store; ca.clearValue = {0, 0, 0, 1};
  WGPURenderPassDescriptor rd{}; rd.colorAttachmentCount = 1; rd.colorAttachments = &ca;
  WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &rd);
  wgpuRenderPassEncoderSetPipeline(pass, pipeline);
  wgpuRenderPassEncoderSetBindGroup(pass, 0, group, 0, nullptr);
  wgpuRenderPassEncoderSetVertexBuffer(pass, 0, vertices, 0, items.size() * sizeof(Instance));
  wgpuRenderPassEncoderDraw(pass, 4, uint32_t(items.size()), 0, 0);
  wgpuRenderPassEncoderEnd(pass);
  WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
  wgpuQueueSubmit(queue, 1, &commands);
  wgpuCommandBufferRelease(commands); wgpuRenderPassEncoderRelease(pass); wgpuCommandEncoderRelease(encoder);
  wgpuTextureViewRelease(view); wgpuTextureRelease(target.texture);
}
}
