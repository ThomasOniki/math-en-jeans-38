#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/compute_pipeline.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fmt/format_string.hpp"
#include "yacsl/math/radians.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/bytes_of.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <dlfcn.h>
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray, vulkan_renderer::GPUBuffer,
    vulkan_renderer::BindGroup, yacsl::u32, yacsl::i32, yacsl::usize,
    yacsl::math::Vec2;

using i32x2 = Vec2<i32>;
#include "constants.inl"

namespace {
struct Square {
  alignas(8) i32x2 pos;
  alignas(4) u32 angle;
};
struct Output {
  alignas(8) Square squares[SQUARE_COUNT];
  alignas(4) u32 size;
};
} // namespace

static Output best_output() {
  auto outputs = yacsl::containers::Vector<Output>(
      usize{THREAD_COUNT_X} * THREAD_COUNT_Y * THREAD_COUNT_Z);
  auto ssbo = GPUBuffer(
      {
          .section_size = outputs.bytes().len(),
          .section_count = 1,
      },
      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
      GPUBuffer::MemoryType::GPUOptimalReadOnly);

  auto bind_group = BindGroup({
      .instance_count = 1,
      .ubos = {},
      .ssbos = {{.buffer = ssbo, .visibility = VK_SHADER_STAGE_COMPUTE_BIT}},
  });

  auto spirv = yacsl::os::File::open(DEMO_BUILD_DIR "/shaders/compute.spv",
                                     yacsl::os::File::OpenFlags::Read)
                   .value()
                   .read();
  auto pipeline = vulkan_renderer::ComputePipeline({
      .shader_code = spirv.slice(),
      .bind_group_layouts = {bind_group.layout()},
  });

  vulkan_renderer::CmdEncoder encoder;
  encoder.begin();
  encoder.bind_pipeline(pipeline);
  encoder.bind_group(bind_group.instance(0), pipeline.layout());
  encoder.dispatch({DISPATCH_SIZE_X, DISPATCH_SIZE_Y, DISPATCH_SIZE_Z});
  encoder.end();
  encoder.submit({
      .wait_infoes = {},
      .signal_semaphore = VK_NULL_HANDLE,
      .signal_fence = VK_NULL_HANDLE,
  });
  vulkan_renderer::CmdEncoder::wait_queue_idle();

  ssbo.read(outputs.bytes());

  Output best_out = outputs[0];
  for (auto const idx : outputs.indices()) {
    if (outputs[idx].size < best_out.size) {
      best_out = outputs[idx];
    }
  }

  yacsl::debug::log_debug("best size: {}", best_out.size);

  return best_out;
}

static void
draw_squares(yacsl::ranges::Slice<Square const, u32> squares) noexcept {
  using yacsl::f32;

  struct Vertex {
    Vec2<f32> pos;
  };

  StackArray<Vertex, usize{SQUARE_COUNT} * 4, usize> vertices = {};
  StackArray<yacsl::u16, usize{SQUARE_COUNT} * 8, usize> indices = {};

  for (u32 const idx : squares.indices()) {
    auto pos = Vec2<f32>(squares[idx].pos);
    pos /= (RANGE + UNIT * 2);
    auto edge = Vec2<f32>(EDGES[squares[idx].angle]) / (RANGE + UNIT * 2);
    yacsl::debug::log_debug("pos: {}, angle: {} rad", pos,
                            static_cast<f32>(squares[idx].angle) /
                                QUARTER_CIRCLE * (yacsl::math::PI_F32 / 2));

    Vec2<f32> edge2 = {-edge[1], edge[0]};
    vertices[idx * 4 + 0].pos = pos;
    vertices[idx * 4 + 1].pos = pos + edge;
    vertices[idx * 4 + 2].pos = pos + edge2;
    vertices[idx * 4 + 3].pos = pos + edge + edge2;

    indices[idx * 8 + 0] = static_cast<yacsl::u16>(idx) * 4 + 1;
    indices[idx * 8 + 1] = static_cast<yacsl::u16>(idx) * 4 + 0;
    indices[idx * 8 + 2] = static_cast<yacsl::u16>(idx) * 4 + 0;
    indices[idx * 8 + 3] = static_cast<yacsl::u16>(idx) * 4 + 2;
    indices[idx * 8 + 4] = static_cast<yacsl::u16>(idx) * 4 + 2;
    indices[idx * 8 + 5] = static_cast<yacsl::u16>(idx) * 4 + 3;
    indices[idx * 8 + 6] = static_cast<yacsl::u16>(idx) * 4 + 3;
    indices[idx * 8 + 7] = static_cast<yacsl::u16>(idx) * 4 + 1;
  }

  auto vbo = GPUBuffer(vertices.bytes(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  auto ibo = GPUBuffer(indices.bytes(), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

  auto ubo = GPUBuffer({.section_size = sizeof(float), .section_count = 2},
                       VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                       GPUBuffer::MemoryType::AlwaysMap);

  auto bind_group = BindGroup({
      .instance_count = 2,
      .ubos = {{.buffer = ubo, .visibility = VK_SHADER_STAGE_VERTEX_BIT}},
      .ssbos = {},
  });

  auto vertex_spirv = yacsl::os::File::open(DEMO_BUILD_DIR "/shaders/vertex.spv",
                                            yacsl::os::File::OpenFlags::Read)
                          .value()
                          .read();
  auto fragment_spirv = yacsl::os::File::open(DEMO_BUILD_DIR "/shaders/fragment.spv",
                                              yacsl::os::File::OpenFlags::Read)
                            .value()
                            .read();

  auto pipeline = vulkan_renderer::RenderPipeline({
      .vertex_desc =
          {
              .attributes = {{
                  .type = vulkan_renderer::VertexAttributeType::F32x2,
                  .offset = offsetof(Vertex, pos),
              }},
              .stride = sizeof(Vertex),
          },
      .vertex_shader_code = vertex_spirv.slice(),
      .fragment_shader_code = fragment_spirv.slice(),
      .bind_group_layouts = {bind_group.layout()},
      .topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
  });

  auto window = vulkan_renderer::Window({
      .size = {800, 800},
      .title = "square packing",
      .frames_in_flight = 2,
  });

  StackArray<vulkan_renderer::CmdEncoder, 2> cmd_encoders;

  while (!window.should_close()) {
    f32 aspect = static_cast<f32>(window.framebuffer_size()[0]) /
                 static_cast<f32>(window.framebuffer_size()[1]);
    ubo.write(yacsl::memory::bytes_of(aspect),
              {.section = window.current_frame_index()});

    auto &cmd_encoder = cmd_encoders[window.current_frame_index()];
    cmd_encoder.begin_rendering(window.current_render_target(),
                                {.r = 0.0, .g = 0.0, .b = 0.0, .a = 1.0});
    cmd_encoder.bind_vertex_buffer(vbo, {0, vbo.padded_section_size()});
    cmd_encoder.bind_index_buffer(ibo, {0, ibo.padded_section_size()},
                                  VK_INDEX_TYPE_UINT16);
    cmd_encoder.bind_group(bind_group.instance(window.current_frame_index()),
                           pipeline.layout());
    cmd_encoder.bind_pipeline(pipeline);
    cmd_encoder.draw_indexed({
        .indices = {0, indices.len()},
        .instances = {0, 1},
        .vbo_offset = 0,
    });
    cmd_encoder.end();

    window.draw_frame(cmd_encoder);
  }
}

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  Output output = best_output();

  draw_squares({output.squares, SQUARE_COUNT});
}
