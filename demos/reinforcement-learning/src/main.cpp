#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fmt/format_string.hpp"
#include "yacsl/math/arithmetic.hpp"
#include "yacsl/math/radians.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/bytes_of.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <dlfcn.h>
#include <unistd.h>
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray, vulkan_renderer::GPUBuffer,
    vulkan_renderer::BindGroup, vulkan_renderer::Window,
    vulkan_renderer::RenderPipeline, yacsl::u32, yacsl::i32, yacsl::f32,
    yacsl::usize, yacsl::math::Vec2;

static const u32 SQUARE_COUNT = 3;
static const i32 FULL_CIRCLE = 32;
/*
import math
c=int(input("Enter circle angle range: "))
u=int(input("Enter unit: "))
m=1/c*2*math.pi
print("".join(f"{{{int(math.cos(a*m)*u)},{int(math.sin(a*m)*u)}}},"for a in
range(c)))
*/
static const Vec2<i32> EDGES[FULL_CIRCLE] = {
    {1024, 0},    {1004, 199},  {946, 391},    {851, 568},    {724, 724},
    {568, 851},   {391, 946},   {199, 1004},   {0, 1024},     {-199, 1004},
    {-391, 946},  {-568, 851},  {-724, 724},   {-851, 568},   {-946, 391},
    {-1004, 199}, {-1024, 0},   {-1004, -199}, {-946, -391},  {-851, -568},
    {-724, -724}, {-568, -851}, {-391, -946},  {-199, -1004}, {0, -1024},
    {199, -1004}, {391, -946},  {568, -851},   {724, -724},   {851, -568},
    {946, -391},  {1004, -199},
};
static const i32 UNIT = 1024;

namespace {
struct Square {
  Vec2<i32> pos;
  i32 angle;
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
  Vec2<i32> edge1 =
      EDGES[static_cast<u32>(square.angle) % static_cast<u32>(FULL_CIRCLE)];
  Vec2<i32> edge2 = {-edge1[1], edge1[0]};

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

// NOLINTNEXTLINE
static bool lines_cross(Vec2<i32> a, Vec2<i32> b, Vec2<i32> c, Vec2<i32> d) {
  bool ab_x_eq = a[0] == b[0];
  bool cd_x_eq = c[0] == d[0];

  if (ab_x_eq || cd_x_eq) {
    if (a[1] > b[1]) {
      Vec2<i32> tmp = a;
      a = b;
      b = tmp;
    }
    if (c[1] > d[1]) {
      Vec2<i32> tmp = c;
      c = d;
      d = tmp;
    }
    if (ab_x_eq && cd_x_eq) {
      return a[0] == c[0] && (a[1] <= d[1] && b[1] >= c[1]);
    }
    if (ab_x_eq) {
      if (c[1] == d[1]) {
        if (a[1] > c[1] || b[1] < c[1]) {
          return false;
        }
        if (c[0] <= d[0]) {
          return c[0] <= a[0] && a[0] <= d[0];
        }
        return d[0] <= a[0] && a[0] <= c[0];
      }
      const Vec2<i32> diff = d - c;
      const i32 slope = diff[1] * UNIT / diff[0];
      const i32 y = (a[0] - c[0]) * slope / UNIT + c[1];
      return a[1] <= y && y <= b[1] && c[1] <= y && y <= d[1];
    }

    if (a[1] == b[1]) {
      if (c[1] > a[1] || d[1] < a[1]) {
        return false;
      }
      if (a[0] <= b[0]) {
        return a[0] <= c[0] && c[0] <= b[0];
      }
      return b[0] <= c[0] && c[0] <= a[0];
    }

    const Vec2<i32> diff = b - a;
    const i32 slope = diff[1] * UNIT / diff[0];
    const i32 y = (c[0] - a[0]) * slope / UNIT + a[1];
    return a[1] <= y && y <= b[1] && c[1] <= y && y <= d[1];
  }

  const Vec2<i32> diff_ab = b - a;
  const Vec2<i32> diff_cd = d - c;
  const i32 slope_ab = (diff_ab[1] * UNIT) / diff_ab[0];
  const i32 slope_cd = (diff_cd[1] * UNIT) / diff_cd[0];

  if (slope_ab == slope_cd) {
    return false;
  }

  if (a[0] > b[0]) {
    Vec2<i32> tmp = a;
    a = b;
    b = tmp;
  }

  const i32 x =
      ((((a[0] * slope_ab - c[0] * slope_cd) / UNIT) - a[1] + c[1]) * UNIT) /
      (slope_ab - slope_cd);
  if (c[0] <= d[0]) {
    return a[0] <= x && x <= b[0] && c[0] <= x && x <= d[0];
  }
  return a[0] <= x && x <= b[0] && d[0] <= x && x <= c[0];
}

static bool check_collisions(Squares const &squares) {
  for (u32 i = 0; i < SQUARE_COUNT - 1; ++i) {
    auto corners0 = get_corners(squares[i]);
    for (u32 j = i + 1; j < SQUARE_COUNT; ++j) {
      auto corners1 = get_corners(squares[j]);

      for (u32 k = 0; k < 4; ++k) {
        for (u32 l = 0; l < 4; ++l) {
          if (lines_cross(corners0[k], corners0[k + 1], corners1[l],
                          corners1[l + 1])) {
            yacsl::debug::log_trace1("AB: [{}, {}] CD: [{}, {}]", corners0[k],
                                     corners0[k + 1], corners1[l],
                                     corners1[l + 1]);
            return true;
          }
        }
      }
    }
  }

  return false;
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

    auto vertex_spirv =
        yacsl::os::File::open(DEMO_BUILD_DIR "/shaders/vertex.spv",
                              yacsl::os::File::OpenFlags::Read)
            .value()
            .read();
    auto fragment_spirv =
        yacsl::os::File::open(DEMO_BUILD_DIR "/shaders/fragment.spv",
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
    for (u32 i = 0; i < SQUARE_COUNT; ++i) {
      self.squares_[i].pos[0] = static_cast<i32>(i) * UNIT * 2;
    }

    while (!self.window_.should_close()) {
      self.learn();
      self.draw_squares();
    }
  }

  void learn(this App &self) noexcept {
    yacsl::debug::assert_(!check_collisions(self.squares_));
    u32 old_loss = get_bounds(self.squares_).size;
    yacsl::debug::log_trace1("Starting loss: {}", old_loss);

    auto try_inc = [&old_loss, &self]<typename T>(T &value, T nudge) {
      value += nudge;
      if (check_collisions(self.squares_)) {
        value -= nudge;
        return;
      }
      u32 new_loss = get_bounds(self.squares_).size;
      value -= nudge;

      T adjust = static_cast<T>(new_loss - old_loss) / 2;
      value += adjust;

      if (check_collisions(self.squares_)) {
        value -= adjust;
        return;
      }

      yacsl::debug::log_trace2("adjustment: {}", adjust);
      yacsl::debug::log_trace2("old loss: {}, new loss: {}", old_loss,
                               new_loss);

      old_loss = new_loss;
    };

    for (u32 i = 0; i < SQUARE_COUNT; ++i) {
      try_inc(self.squares_[i].pos[0], 1);
      try_inc(self.squares_[i].pos[0], -1);
      try_inc(self.squares_[i].pos[1], 1);
      try_inc(self.squares_[i].pos[1], -1);
      try_inc(self.squares_[i].angle, 1);
      try_inc(self.squares_[i].angle, -1);
    }

    yacsl::debug::assert_(!check_collisions(self.squares_));

    yacsl::debug::log_trace1("FINAL LOSS: {}", get_bounds(self.squares_).size);
    for (auto const idx : self.squares_.indices()) {
      auto corners = get_corners(self.squares_[idx]);
      yacsl::debug::log_trace1("squares[{}]: {} {} {} {}", idx, corners[0],
                               corners[1], corners[2], corners[3]);
    }
  }

  void draw_squares(this App &self) noexcept {
    StackArray<Vertex, usize{SQUARE_COUNT} * 4, usize> vertices = {};

    Bounds bounds = get_bounds(self.squares_);

    for (u32 i = 0; i < SQUARE_COUNT; ++i) {
      auto pos = Vec2<f32>(self.squares_[i].pos);

      yacsl::debug::log_debug(
          "pos: {}, angle: {} rad ({})", pos / UNIT,
          static_cast<f32>(self.squares_[i].angle % FULL_CIRCLE) / FULL_CIRCLE *
              (2 * yacsl::math::PI_F32),
          self.squares_[i].angle % FULL_CIRCLE);

      pos[0] -= static_cast<f32>(bounds.min_x);
      pos[1] -= static_cast<f32>(bounds.min_y);

      pos[0] -= static_cast<f32>(bounds.width) / 2;
      pos[1] -= static_cast<f32>(bounds.height) / 2;

      auto edge = Vec2<f32>(EDGES[static_cast<u32>(self.squares_[i].angle) %
                                  static_cast<u32>(FULL_CIRCLE)]);

      pos[0] *= 2 / (static_cast<f32>(bounds.size) + UNIT);
      pos[1] *= 2 / (static_cast<f32>(bounds.size) + UNIT);
      edge *= 2 / (static_cast<f32>(bounds.size) + UNIT);
      // pos[0] /= (SQUARE_COUNT * UNIT + UNIT);
      // pos[1] /= (SQUARE_COUNT * UNIT + UNIT);
      // edge /= (SQUARE_COUNT * UNIT + UNIT);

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
  Squares squares_ = {};
};
} // namespace

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  auto app = App();
  app.run();
}
