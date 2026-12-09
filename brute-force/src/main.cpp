#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
// #include "vulkan-renderer/compute_pipeline.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
// #include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/arithmetic.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/bytes_of.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/ranges/string_view.hpp"
#include "yacsl/type_aliases.hpp"
#include <dlfcn.h>
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray, vulkan_renderer::GPUBuffer,
    vulkan_renderer::BindGroup, yacsl::u32, yacsl::math::Vec2;

using u32x2 = Vec2<u32>;
#include "constants.inl"

struct Square {
  alignas(8) u32x2 pos;
  alignas(4) u32 angle;
};

struct Output {
  alignas(8) Square squares[SQUARE_COUNT];
  alignas(4) u32 size;
};

namespace cpu {
StackArray<u32x2, 4> corners(Square square) {
  u32x2 edge1 = EDGES[square.angle];
  u32x2 edge2 = {-edge1[1], edge1[0]};

  return {
      square.pos,
      square.pos + edge1,
      square.pos + edge1 + edge2,
      square.pos + edge2,
  };
}

bool lines_cross_impl(u32x2 a, u32x2 b, u32x2 c, u32x2 d) {
  if (a[0] == b[0] && c[0] == d[0]) {
    if (a[1] > b[1]) {
      u32x2 tmp = a;
      a = b;
      b = tmp;
    }
    if (c[1] > d[1]) {
      u32x2 tmp = c;
      c = d;
      d = tmp;
    }
    return b[1] < c[1] && a[1] > d[1];
  } else if (a[0] == b[0]) {
    const u32x2 diff = d - c;
    const u32 slope = diff[1] * UNIT / diff[0];
    const u32 y = (a[0] - c[0]) * slope + c[1];
    yacsl::debug::log_trace2("y: {}", y);
    if (a[1] > b[1]) {
      if (c[0] > d[0]) {
        return y > b[1] && y < a[1] && d[0] < a[0] && c[0] > a[0];
      } else {
        return y > b[1] && y < a[1] && c[0] > a[0] && d[0] < a[0];
      }
    } else {
      if (c[0] > d[0]) {
        return y > a[1] && y < b[1] && d[0] < a[0] && c[0] > a[0];
      } else {
        return y > a[1] && y < b[1] && c[0] > a[0] && d[0] < a[0];
      }
    }
  } else if (c[0] == d[0]) {
    const u32x2 diff = b - a;
    const u32 slope = diff[1] * UNIT / diff[0];
    const u32 y = (c[0] - a[0]) * slope + a[1];
    yacsl::debug::log_trace2("y: {}", y);
    if (c[1] > d[1]) {
      if (a[0] > b[0]) {
        return y > d[1] && y < c[1] && b[0] < c[0] && b[0] > b[0];
      } else {
        return y > d[1] && y < c[1] && a[0] < c[0] && b[0] > c[0];
      }
    } else {
      if (a[0] > b[0]) {
        return y > c[1] && y < a[1] && b[0] < c[0] && b[0] > b[0];
      } else {
        return y > c[1] && y < a[1] && a[0] < c[0] && b[0] > c[0];
      }
    }
  }

  if (a[0] > b[0]) {
    u32x2 tmp = a;
    a = b;
    b = tmp;
  }
  if (c[0] > d[0]) {
    u32x2 tmp = c;
    c = d;
    d = tmp;
  }

  const u32x2 diff_ab = b - a;
  const u32x2 diff_cd = d - c;
  const u32 slope_ab = diff_ab[1] * UNIT / diff_ab[0];
  const u32 slope_cd = diff_cd[1] * UNIT / diff_cd[0];

  const u32 x =
      (slope_ab * a[0] - a[1] - slope_cd * c[0] + c[1]) / (slope_ab + slope_cd);
  yacsl::debug::log_trace2("x: {}", x);
  return x > a[0] && x < b[0] && x > c[0] && x < d[0];
}

void draw_points(u32x2 a, u32x2 b, u32x2 c, u32x2 d,
                 yacsl::debug::Logger::Level lvl) {
  constexpr u32 size = RANGE + OFFSET * 2;
  StackArray<char, size * size> buf;
  for (char &chr : buf) {
    chr = '.';
  }
  for (u32 i = size - 1; i < buf.len(); i += size) {
    buf[i] = '\n';
  }
  buf[a[0] + a[1] * size] = 'A';
  buf[b[0] + b[1] * size] = 'B';
  buf[c[0] + c[1] * size] = 'C';
  buf[d[0] + d[1] * size] = 'D';
  yacsl::debug::log(lvl, "POINTS:\n{}",
                    yacsl::ranges::StringView(buf.data(), buf.len()));
}

bool lines_cross(u32x2 a, u32x2 b, u32x2 c, u32x2 d) {
  yacsl::debug::log_trace2("[{}, {}] and [{}, {}]", a, b, c, d);
  bool ret = lines_cross_impl(a, b, c, d);
  yacsl::debug::log_trace2("returned {}", ret);
  draw_points(a, b, c, d, yacsl::debug::Logger::Level::Trace2);
  return ret;
}

using yacsl::math::min, yacsl::math::max;

Output outputs[THREAD_COUNT_X * THREAD_COUNT_Y * THREAD_COUNT_Z];

void main(yacsl::math::Vec3<u32> tid) {
  Output out = {};

  out.squares[0].pos[0] = OFFSET + tid[0];
  out.squares[0].pos[1] = OFFSET + tid[1];
  out.squares[0].angle = tid[2];
  out.size = static_cast<u32>(-1);

  Output best_out = out;

  u32 square_index = 0;
  while (square_index != SQUARE_COUNT) {
    bool collide = false;
    for (u32 i = 0; i < SQUARE_COUNT - 1 && !collide; ++i) {
      for (u32 j = i + 1; j < SQUARE_COUNT; ++j) {
        StackArray<u32x2, 4> corners0 = corners(out.squares[i]);
        StackArray<u32x2, 4> corners1 = corners(out.squares[j]);
        if (lines_cross(corners0[0], corners0[1], corners1[0], corners1[1]) ||
            lines_cross(corners0[1], corners0[2], corners1[0], corners1[1]) ||
            lines_cross(corners0[2], corners0[3], corners1[0], corners1[1]) ||
            lines_cross(corners0[3], corners0[0], corners1[0], corners1[1]) ||
            lines_cross(corners0[0], corners0[1], corners1[1], corners1[2]) ||
            lines_cross(corners0[1], corners0[2], corners1[1], corners1[2]) ||
            lines_cross(corners0[2], corners0[3], corners1[1], corners1[2]) ||
            lines_cross(corners0[3], corners0[0], corners1[1], corners1[2]) ||
            lines_cross(corners0[0], corners0[1], corners1[2], corners1[3]) ||
            lines_cross(corners0[1], corners0[2], corners1[2], corners1[3]) ||
            lines_cross(corners0[2], corners0[3], corners1[2], corners1[3]) ||
            lines_cross(corners0[3], corners0[0], corners1[2], corners1[3]) ||
            lines_cross(corners0[0], corners0[1], corners1[3], corners1[0]) ||
            lines_cross(corners0[1], corners0[2], corners1[3], corners1[0]) ||
            lines_cross(corners0[2], corners0[3], corners1[3], corners1[0]) ||
            lines_cross(corners0[3], corners0[0], corners1[3], corners1[0]) ||
            (corners0[0][0] == corners1[0][0] &&
             corners0[0][1] == corners1[0][1] &&
             corners0[1][0] == corners1[1][0] &&
             corners0[1][1] == corners1[1][1] &&
             corners0[2][0] == corners1[2][0] &&
             corners0[2][1] == corners1[2][1] &&
             corners0[3][0] == corners1[3][0] &&
             corners0[3][1] == corners1[3][1])) {
          collide = true;
          break;
        }
      }
    }

    if (!collide) {
      u32 min_x = out.squares[0].pos[0];
      u32 min_y = out.squares[0].pos[1];
      u32 max_x = out.squares[0].pos[0];
      u32 max_y = out.squares[0].pos[1];
      for (u32 i = 0; i < SQUARE_COUNT; ++i) {
        StackArray<u32x2, 4> cornersv = corners(out.squares[i]);
        min_x = min(min_x, cornersv[0][0]);
        min_x = min(min_x, cornersv[1][0]);
        min_x = min(min_x, cornersv[2][0]);
        min_x = min(min_x, cornersv[3][0]);

        max_x = max(max_x, cornersv[0][0]);
        max_x = max(max_x, cornersv[1][0]);
        max_x = max(max_x, cornersv[2][0]);
        max_x = max(max_x, cornersv[3][0]);

        min_y = min(min_y, cornersv[0][1]);
        min_y = min(min_y, cornersv[1][1]);
        min_y = min(min_y, cornersv[2][1]);
        min_y = min(min_y, cornersv[3][1]);

        max_y = max(max_y, cornersv[0][1]);
        max_y = max(max_y, cornersv[1][1]);
        max_y = max(max_y, cornersv[2][1]);
        max_y = max(max_y, cornersv[3][1]);
      }
      out.size = max(max_x - min_x, max_y - min_y);
      if (out.size < best_out.size) {
        yacsl::debug::log_trace1("x: [{},{}], y: [{},{}], size: {}", min_x,
                                 max_x, min_y, max_y, out.size);
        cpu::draw_points({min_x, min_y}, {min_x, min_y}, {max_x, max_y},
                         {max_x, max_y}, yacsl::debug::Logger::Level::Trace1);
        for (auto const &sq : out.squares) {
          auto corners = cpu::corners(sq);
          cpu::draw_points(corners[0], corners[1], corners[2], corners[3],
                           yacsl::debug::Logger::Level::Trace1);
        }
        best_out = out;
      }
    }

    for (square_index = 1;;) {
      out.squares[square_index].pos[0] += 1;
      if (out.squares[square_index].pos[0] != OFFSET + RANGE) {
        break;
      }
      out.squares[square_index].pos[0] = OFFSET;
      out.squares[square_index].pos[1] += 1;
      if (out.squares[square_index].pos[1] != OFFSET + RANGE) {
        break;
      }
      out.squares[square_index].pos[1] = OFFSET;
      out.squares[square_index].angle += 1;
      if (out.squares[square_index].angle != QUARTER_CIRCLE) {
        break;
      }
      out.squares[square_index].angle = 0;
      square_index += 1;
      if (square_index == SQUARE_COUNT) {
        break;
      }
    }
  }

  const u32 flat_tid = tid[0] + tid[1] * THREAD_COUNT_X +
                       tid[2] * THREAD_COUNT_X * THREAD_COUNT_Y;

  yacsl::debug::log_debug("best sizes[{}]: {}", flat_tid, best_out.size);

  outputs[flat_tid] = best_out;
}
} // namespace cpu

static Output best_output() {
  //  auto outputs = yacsl::containers::Vector<Output>(
  //      DISPATCH_SIZE_X * DISPATCH_SIZE_Y * DISPATCH_SIZE_Z);
  //  auto ssbo = GPUBuffer(
  //      {
  //          .section_size = outputs.bytes().len(),
  //          .section_count = 1,
  //      },
  //      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
  //      GPUBuffer::MemoryType::GPUOptimalReadOnly);
  //
  //  auto bind_group = BindGroup({
  //      .instance_count = 1,
  //      .ubos = {},
  //      .ssbos = {{.buffer = ssbo, .visibility =
  //      VK_SHADER_STAGE_COMPUTE_BIT}},
  //  });
  //
  //  auto spirv =
  //      yacsl::os::File::open(BRUTE_FORCE_BUILD_DIR "/shaders/compute.spv",
  //                            yacsl::os::File::OpenFlags::Read)
  //          .value()
  //          .read();
  //  auto pipeline = vulkan_renderer::ComputePipeline({
  //      .shader_code = spirv.slice(),
  //      .bind_group_layouts = {bind_group.layout()},
  //  });
  //
  //  vulkan_renderer::CmdEncoder encoder;
  //  encoder.begin();
  //  encoder.bind_pipeline(pipeline);
  //  encoder.bind_group(bind_group.instance(0), pipeline.layout());
  //  encoder.dispatch({DISPATCH_SIZE_X, DISPATCH_SIZE_Y, DISPATCH_SIZE_Z});
  //  encoder.end();
  //  encoder.submit({
  //      .wait_infoes = {},
  //      .signal_semaphore = VK_NULL_HANDLE,
  //      .signal_fence = VK_NULL_HANDLE,
  //  });
  //  vulkan_renderer::CmdEncoder::wait_queue_idle();
  //
  //  ssbo.read(outputs.bytes());
  //
  // Output best_out = outputs[0];
  // for (auto const &out : outputs) {
  //   yacsl::debug::log_debug("size: {}", out.size);
  //   if (out.size < best_out.size) {
  //     best_out = out;
  //   }
  // }

  for (u32 z = 0; z < DISPATCH_SIZE_Z; ++z) {
    for (u32 y = 0; y < DISPATCH_SIZE_Y; ++y) {
      for (u32 x = 0; x < DISPATCH_SIZE_X; ++x) {
        cpu::main({x, y, z});
      }
    }
  }

  Output best_out = cpu::outputs[0];
  for (auto const &out : cpu::outputs) {
    yacsl::debug::log_debug("size: {}", out.size);
    if (out.size < best_out.size) {
      best_out = out;
    }
  }
  return best_out;
}

static void
draw_squares(yacsl::ranges::Slice<Square const, u32> squares) noexcept {
  using yacsl::f32;

  struct Vertex {
    Vec2<f32> pos;
  };

  StackArray<Vertex, SQUARE_COUNT * 4, yacsl::usize> vertices = {};
  StackArray<yacsl::u16, SQUARE_COUNT * 6, yacsl::usize> indices = {};

  for (u32 const idx : squares.indices()) {
    auto pos = Vec2<f32>(squares[idx].pos);
    pos -= {OFFSET, OFFSET};
    pos /= (RANGE + OFFSET);
    auto edge = Vec2<f32>(EDGES[squares[idx].angle]) / (RANGE + OFFSET);
    yacsl::debug::log_debug("pos: {}, edge: {}", pos, edge);

    Vec2<f32> edge2 = {-edge[1], edge[0]};
    vertices[idx * 4 + 0].pos = pos;
    vertices[idx * 4 + 1].pos = pos + edge;
    vertices[idx * 4 + 2].pos = pos + edge2;
    vertices[idx * 4 + 3].pos = pos + edge + edge2;

    indices[idx * 6 + 0] = static_cast<yacsl::u16>(idx) * 4 + 0;
    indices[idx * 6 + 1] = static_cast<yacsl::u16>(idx) * 4 + 2;
    indices[idx * 6 + 2] = static_cast<yacsl::u16>(idx) * 4 + 1;
    indices[idx * 6 + 3] = static_cast<yacsl::u16>(idx) * 4 + 1;
    indices[idx * 6 + 4] = static_cast<yacsl::u16>(idx) * 4 + 2;
    indices[idx * 6 + 5] = static_cast<yacsl::u16>(idx) * 4 + 3;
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

  auto vertex_spirv =
      yacsl::os::File::open(BRUTE_FORCE_BUILD_DIR "/shaders/vertex.spv",
                            yacsl::os::File::OpenFlags::Read)
          .value()
          .read();
  auto fragment_spirv =
      yacsl::os::File::open(BRUTE_FORCE_BUILD_DIR "/shaders/fragment.spv",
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
                                {.r = 1.0, .g = 1.0, .b = 1.0, .a = 1.0});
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
  yacsl::debug::log_debug("best size: {}", output.size);

  draw_squares({output.squares, SQUARE_COUNT});
}
