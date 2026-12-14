#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/arithmetic.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/meta/limits.hpp"
#include "yacsl/os/file.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using vulkan_renderer::GPUBuffer;
using vulkan_renderer::VertexDesc, vulkan_renderer::VertexAttributeType;
using vulkan_renderer::Window;
using yacsl::containers::StackArray, yacsl::usize, yacsl::u16;
using yacsl::math::Vec2, yacsl::math::Vec3, yacsl::f32, yacsl::u32;

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  struct Vertex {
    Vec2<f32> pos;
    Vec3<yacsl::u8> color;
  };

  auto vbo = GPUBuffer({.section_size = sizeof(Vertex) * 8, .section_count = 2},
                       VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                       GPUBuffer::MemoryType::AlwaysMap);

  auto vertex_desc = VertexDesc{
      .attributes = {{
                         .type = VertexAttributeType::F32x2,
                         .offset = offsetof(Vertex, pos),
                     },
                     {
                         .type = VertexAttributeType::U8x4,
                         .offset = offsetof(Vertex, color),
                     }},
      .stride = sizeof(Vertex),
  };

  auto vertex_spirv = yacsl::os::File::open(DEMO_BUILD_DIR "/shaders/vertex.spv",
                                            yacsl::os::File::OpenFlags::Read)
                          .value()
                          .read();
  auto fragment_spirv = yacsl::os::File::open(DEMO_BUILD_DIR "/shaders/fragment.spv",
                                              yacsl::os::File::OpenFlags::Read)
                            .value()
                            .read();

  auto pipeline = vulkan_renderer::RenderPipeline({
      .vertex_desc = vertex_desc,
      .vertex_shader_code = vertex_spirv.slice(),
      .fragment_shader_code = fragment_spirv.slice(),
      .bind_group_layouts = {},
      .topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
  });

  auto window = Window({
      .size = {800, 800},
      .title = "hello triangle",
      .frames_in_flight = 2,
  });

  auto cmd_encoders = yacsl::containers::Vector<vulkan_renderer::CmdEncoder>(
      window.frames_in_flight());

  auto vertices = StackArray<Vertex, 4 * 3 + 2, usize>({
      {.pos = {-0.5F, -0.5F}, .color = {255, 255, 255}},
      {.pos = {-0.5F, +0.5F}, .color = {255, 255, 255}},
      {.pos = {+0.5F, -0.5F}, .color = {255, 255, 255}},
      {.pos = {+0.5F, +0.5F}, .color = {255, 255, 255}},
      {.pos = {-1.0F, -1.0F}, .color = {255, 0, 0}},
      {.pos = {-1.0F, -1.0F}, .color = {255, 0, 0}},
      {.pos = {-1.0F, +1.0F}, .color = {255, 0, 0}},
      {.pos = {+1.0F, -1.0F}, .color = {255, 0, 0}},
      {.pos = {+1.0F, +1.0F}, .color = {255, 0, 0}},
      {.pos = {-1.0F, +1.0F}, .color = {255, 0, 0}},
      {.pos = {+1.0F, -1.0F}, .color = {255, 0, 0}},
      {.pos = {+1.0F, +1.0F}, .color = {255, 0, 0}},
      {.pos = {+0.0F, -1.0F}, .color = {0, 0, 255}},
      {.pos = {+0.0F, +1.0F}, .color = {0, 0, 255}},
  });

  bool last_lmb = false;

  u32 grabbed_point = 0;

  while (!window.should_close()) {
    auto &encoder = cmd_encoders[window.current_frame_index()];

    if (!last_lmb && window.key_pressed(Window::Key::LMB)) {
      for (u32 i = 0; i < 4; ++i) {
        f32 diff_x = yacsl::math::abs(vertices[i].pos[0] -
                                      window.mouse_pos_normalized()[0]);
        f32 diff_y = yacsl::math::abs(vertices[i].pos[1] -
                                      window.mouse_pos_normalized()[1]);
        if (diff_x * diff_x + diff_y * diff_y < 0.01F) {
          grabbed_point = i;
          break;
        }
      }
    } else if (!window.key_pressed(Window::Key::LMB)) {
      grabbed_point = yacsl::meta::Limits<u32>::MAX;
    }
    last_lmb = window.key_pressed(Window::Key::LMB);

    auto A = vertices[0].pos;
    auto B = vertices[1].pos;
    auto C = vertices[2].pos;
    auto D = vertices[3].pos;

    yacsl::debug::log_debug("A, B, C, D: {}, {}, {}, {}", A, B, C, D);

    auto AB = B - A;
    auto CD = D - C;

    auto m_A = AB[1] / AB[0];
    auto m_C = CD[1] / CD[0];
    f32 x = (A[0] * m_A - A[1] - C[0] * m_C + C[1]) / (m_A - m_C);
    yacsl::debug::log_debug("x: {}", x);

    vertices[0].pos = A;
    vertices[1].pos = B;
    vertices[2].pos = C;
    vertices[3].pos = D;

    for (u32 i = 0; i < 4; i += 2) {
      if ((vertices[i + 0].pos[0] <= x && x <= vertices[i + 1].pos[0]) ||
          (vertices[i + 1].pos[0] <= x && x <= vertices[i + 0].pos[0])) {
        vertices[i + 0].color = {0, 255, 0};
        vertices[i + 1].color = {0, 255, 0};
      } else {
        vertices[i + 0].color = {255, 255, 255};
        vertices[i + 1].color = {255, 255, 255};
      }

      Vec2<f32> p1 = vertices[i].pos;
      Vec2<f32> p2 = vertices[i + 1].pos;
      Vec2<f32> line = (p2 - p1).normalized() * 2;
      vertices[4 + i * 2 + 0].pos = p1;
      vertices[4 + i * 2 + 1].pos = p1 - line;
      vertices[4 + i * 2 + 2].pos = p2;
      vertices[4 + i * 2 + 3].pos = p2 + line;
    }

    vertices[4ZU * 3].pos[0] = x;
    vertices[4ZU * 3 + 1].pos[0] = x;

    if (grabbed_point != yacsl::meta::Limits<u32>::MAX) {
      vertices[grabbed_point].pos = window.mouse_pos_normalized();
    }

    vbo.write(vertices.bytes(), {.section = window.current_frame_index()});

    encoder.begin_rendering(window.current_render_target(),
                            {.r = 0.0, .g = 0.0, .b = 0.0, .a = 1.0});
    encoder.bind_vertex_buffer(
        vbo, {
                 window.current_frame_index() * vbo.padded_section_size(),
                 window.current_frame_index() * vbo.padded_section_size() +
                     vertices.bytes().len(),
             });
    encoder.bind_pipeline(pipeline);
    encoder.draw({
        .vertices = {0, vertices.len()},
        .instances = {0, 1},
    });
    encoder.end();

    window.draw_frame(encoder);
  }
  yacsl::debug::flush_logger();
}
