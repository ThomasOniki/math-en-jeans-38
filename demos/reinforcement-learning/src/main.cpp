#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fmt/format_string.hpp"
#include "yacsl/math/arithmetic.hpp"
#include "yacsl/math/radians.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/bytes_of.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <dlfcn.h>
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray, vulkan_renderer::GPUBuffer,
    vulkan_renderer::BindGroup, vulkan_renderer::Window,
    vulkan_renderer::RenderPipeline, yacsl::u32, yacsl::i32, yacsl::f32,
    yacsl::usize, yacsl::math::Vec2;

using i32x2 = Vec2<i32>;

static const u32 SQUARE_COUNT = 3;
static const u32 QUARTER_CIRCLE = 8;
/*
import math
c=int(input("Enter quarter circle angle range: "))
u=int(input("Enter unit: "))
m=1/c/2*math.pi
print("".join(f"{{{int(math.cos(a*m)*u)},{int(math.sin(a*m)*u)}}},"for a in
range(c)))
*/
static const i32x2 EDGES[QUARTER_CIRCLE] = {
    {4096, 0},    {4017, 799},  {3784, 1567}, {3405, 2275},
    {2896, 2896}, {2275, 3405}, {1567, 3784}, {799, 4017},
};
static const i32 UNIT = 0x1000;

namespace {
struct Square {
  i32x2 pos;
  u32 angle;
};
using Squares = StackArray<Square, SQUARE_COUNT>;
struct Bounds {
  i32 min_x;
  i32 max_x;
  i32 min_y;
  i32 max_y;
  u32 width;
  u32 height;
  u32 size;
};
} // namespace

static StackArray<Vec2<i32>, 5> get_corners(Square square) {
  i32x2 edge1 = EDGES[square.angle];
  i32x2 edge2 = {-edge1[1], edge1[0]};

  return {
      square.pos,         square.pos + edge1, square.pos + edge1 + edge2,
      square.pos + edge2, square.pos,
  };
}

static Bounds get_bounds(Squares const &squares) {
  using yacsl::math::min, yacsl::math::max;

  Bounds bounds = {
      .min_x = squares[0].pos[0],
      .max_x = squares[0].pos[0],
      .min_y = squares[0].pos[1],
      .max_y = squares[0].pos[1],
      .width = 0,
      .height = 0,
      .size = 0,
  };
  for (Square square : squares) {
    auto corners = get_corners(square);
    for (auto corner : corners) {
      bounds.min_x = min(bounds.min_x, corner[0]);
      bounds.max_x = max(bounds.max_x, corner[0]);
      bounds.min_y = min(bounds.min_y, corner[1]);
      bounds.max_y = max(bounds.max_y, corner[1]);
    }
  }

  bounds.width = static_cast<u32>(bounds.max_x - bounds.min_x);
  bounds.height = static_cast<u32>(bounds.max_y - bounds.min_y);

  bounds.size = max(bounds.width, bounds.height);

  return bounds;
}

namespace {
class App {
public:
  struct Vertex {
    Vec2<f32> pos;
  };

  explicit App() noexcept
      : window_({
            .size = {800, 800},
            .title = "reinforcement learning demo",
            .frames_in_flight = 2,
        }),
        vbo_({.section_size = sizeof(Vertex) * SQUARE_COUNT * 4,
              .section_count = 2},
             VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
             GPUBuffer::MemoryType::AlwaysMap),
        ubo_({.section_size = sizeof(float), .section_count = 2},
             VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
             GPUBuffer::MemoryType::AlwaysMap),
        bind_group_({
            .instance_count = 2,
            .ubos = {{.buffer = ubo_,
                      .visibility = VK_SHADER_STAGE_VERTEX_BIT}},
            .ssbos = {},
        }) {
    StackArray<yacsl::u16, usize{SQUARE_COUNT} * 8, usize> indices = {};

    for (u32 i = 0; i < SQUARE_COUNT; ++i) {
      indices[i * 8 + 0] = static_cast<yacsl::u16>(i) * 4 + 1;
      indices[i * 8 + 1] = static_cast<yacsl::u16>(i) * 4 + 0;
      indices[i * 8 + 2] = static_cast<yacsl::u16>(i) * 4 + 0;
      indices[i * 8 + 3] = static_cast<yacsl::u16>(i) * 4 + 2;
      indices[i * 8 + 4] = static_cast<yacsl::u16>(i) * 4 + 2;
      indices[i * 8 + 5] = static_cast<yacsl::u16>(i) * 4 + 3;
      indices[i * 8 + 6] = static_cast<yacsl::u16>(i) * 4 + 3;
      indices[i * 8 + 7] = static_cast<yacsl::u16>(i) * 4 + 1;
    }
    ibo_ = GPUBuffer(indices.bytes(), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

    auto vertex_spirv = yacsl::os::File::open(REINFORCEMENT_LEARNING_BUILD_DIR
                                              "/shaders/vertex.spv",
                                              yacsl::os::File::OpenFlags::Read)
                            .value()
                            .read();
    auto fragment_spirv =
        yacsl::os::File::open(REINFORCEMENT_LEARNING_BUILD_DIR
                              "/shaders/fragment.spv",
                              yacsl::os::File::OpenFlags::Read)
            .value()
            .read();

    pipeline_ = RenderPipeline({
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
        .bind_group_layouts = {bind_group_.layout()},
        .topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
    });
  }

  void run(this App &self) noexcept {
    Squares squares = {};

    for (u32 i = 0; i < SQUARE_COUNT; ++i) {
      squares[i].pos[0] = static_cast<i32>(i) * UNIT * 2;
    }

    while (!self.window_.should_close()) {
      self.draw_squares(squares);
    }
  }

  void draw_squares(this App &self, Squares const &squares) noexcept {
    StackArray<Vertex, usize{SQUARE_COUNT} * 4, usize> vertices = {};

    Bounds bounds = get_bounds(squares);

    for (u32 i = 0; i < SQUARE_COUNT; ++i) {
      auto pos = Vec2<f32>(squares[i].pos);

      pos[0] -= static_cast<f32>(bounds.min_x);
      pos[1] -= static_cast<f32>(bounds.min_y);

      pos[0] -= static_cast<f32>(bounds.width) / 2;
      pos[1] -= static_cast<f32>(bounds.height) / 2;

      auto edge = Vec2<f32>(EDGES[squares[i].angle]);

      pos[0] *= 2 / (static_cast<f32>(bounds.size) + UNIT);
      pos[1] *= 2 / (static_cast<f32>(bounds.size) + UNIT);
      edge *= 2 / (static_cast<f32>(bounds.size) + UNIT);

      yacsl::debug::log_debug("pos: {}, angle: {} rad", pos,
                              static_cast<f32>(squares[i].angle) /
                                  QUARTER_CIRCLE * (yacsl::math::PI_F32 / 2));

      Vec2<f32> edge2 = {-edge[1], edge[0]};
      vertices[i * 4 + 0].pos = pos;
      vertices[i * 4 + 1].pos = pos + edge;
      vertices[i * 4 + 2].pos = pos + edge2;
      vertices[i * 4 + 3].pos = pos + edge + edge2;
    }

    self.vbo_.write(vertices.bytes());

    f32 aspect = static_cast<f32>(self.window_.framebuffer_size()[0]) /
                 static_cast<f32>(self.window_.framebuffer_size()[1]);
    self.ubo_.write(yacsl::memory::bytes_of(aspect),
                    {.section = self.window_.current_frame_index()});

    auto &cmd_encoder = self.cmd_encoders_[self.window_.current_frame_index()];
    cmd_encoder.begin_rendering(self.window_.current_render_target(),
                                {.r = 0.0, .g = 0.0, .b = 0.0, .a = 1.0});
    cmd_encoder.bind_vertex_buffer(self.vbo_,
                                   {0, self.vbo_.padded_section_size()});
    cmd_encoder.bind_index_buffer(
        self.ibo_, {0, self.ibo_.padded_section_size()}, VK_INDEX_TYPE_UINT16);
    cmd_encoder.bind_group(
        self.bind_group_.instance(self.window_.current_frame_index()),
        self.pipeline_.layout());
    cmd_encoder.bind_pipeline(self.pipeline_);
    cmd_encoder.draw_indexed({
        .indices = {0, SQUARE_COUNT * 8},
        .instances = {0, 1},
        .vbo_offset = 0,
    });
    cmd_encoder.end();

    self.window_.draw_frame(cmd_encoder);
  }

private:
  vulkan_renderer::Window window_;
  StackArray<vulkan_renderer::CmdEncoder, 2> cmd_encoders_;
  GPUBuffer vbo_;
  GPUBuffer ibo_;
  GPUBuffer ubo_;
  BindGroup bind_group_;
  RenderPipeline pipeline_;
};
} // namespace

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  auto app = App();
  app.run();
}
