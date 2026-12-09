typealias f32 = float32_t;
typealias u32 = uint32_t;
typealias i32 = int32_t;
typealias i32x2 = int32_t2;
typealias u32x2 = uint32_t2;
typealias u32x3 = uint32_t3;

#include "../src/constants.inl"

struct Square {
  u32x2 pos;
  u32 angle;
};

struct Output {
  Square squares[SQUARE_COUNT];

  u32 size;
};

RWStructuredBuffer<Output> outputs;

// u32x2[4] corners(Square square) {
//   u32x2 edge1 = EDGES[square.angle];
//   u32x2 edge2 = { -edge1.y, edge1.x };
//
//   return {
//     square.pos,
//     square.pos + edge1,
//     square.pos + edge1 + edge2,
//     square.pos + edge2,
//   };
// }
//
// bool lines_cross(u32x2 a, u32x2 b, u32x2 c, u32x2 d) {
//   if (a.x == b.x && c.x == d.x) {
//     if (a.y > b.y) {
//       u32x2 tmp = a;
//       a = b;
//       b = tmp;
//     }
//     if (c.y > d.y) {
//       u32x2 tmp = c;
//       c = d;
//       d = tmp;
//     }
//     return b.y < c.y || a.y > d.y;
//   } else if (a.x == b.x) {
//     const u32x2 diff = d - c;
//     const u32 slope = diff.y * UNIT / diff.x;
//     const u32 y = (a.x - c.x) * slope - c.y;
//     if (a.y > b.y) {
//       return y < b.y || y > a.y;
//     } else {
//       return y < a.y || y > b.y;
//     }
//   } else {
//     const u32x2 diff = b - a;
//     const u32 slope = diff.y * UNIT / diff.x;
//     const u32 y = (c.x - a.x) * slope - a.y;
//     if (c.y > d.y) {
//       return y < d.y || y > c.y;
//     } else {
//       return y < c.y || y > d.y;
//     }
//   }
//
//   if (a.x > b.x) {
//     u32x2 tmp = a;
//     a = b;
//     b = tmp;
//   }
//   if (c.x > d.x) {
//     u32x2 tmp = c;
//     c = d;
//     d = tmp;
//   }
//
//   const u32x2 diff0 = b - a;
//   const u32x2 diff1 = d - c;
//   const u32 slope0 = diff0.y * UNIT / diff0.x;
//   const u32 slope1 = diff1.y * UNIT / diff1.x;
//
//   const u32 x = (slope0 * a.x - a.y - slope1 * c.x + c.y) / (slope0 +
//   slope1); return x < a.x || x > b.x || x < c.x || x > d.x;
// }

[shader("compute")]
[numthreads(GROUP_SIZE_X, GROUP_SIZE_Y, GROUP_SIZE_Z)]
void main(u32x3 tid: SV_DispatchThreadID) {
  //  Output out = {};
  //
  //  out.squares[0].pos.x = OFFSET + tid.x;
  //  out.squares[0].pos.y = OFFSET + tid.y;
  //  out.squares[0].angle = tid.z;
  //  out.size = (u32)-1;
  //
  //  Output best_out = out;
  //
  //  u32 square_index = 0;
  //  while (square_index != SQUARE_COUNT) {
  //    bool collide = false;
  //    for (u32 i = 0; i < SQUARE_COUNT - 1 && !collide; ++i) {
  //      for (u32 j = i + 1; j < SQUARE_COUNT; ++j) {
  //        u32x2[4] corners0 = corners(out.squares[i]);
  //        u32x2[4] corners1 = corners(out.squares[j]);
  //        if (lines_cross(corners0[0], corners0[1], corners1[0], corners1[1])
  //        ||
  //            lines_cross(corners0[1], corners0[2], corners1[0], corners1[1])
  //            || lines_cross(corners0[2], corners0[3], corners1[0],
  //            corners1[1]) || lines_cross(corners0[3], corners0[0],
  //            corners1[0], corners1[1]) || lines_cross(corners0[0],
  //            corners0[1], corners1[1], corners1[2]) ||
  //            lines_cross(corners0[1], corners0[2], corners1[1], corners1[2])
  //            || lines_cross(corners0[2], corners0[3], corners1[1],
  //            corners1[2]) || lines_cross(corners0[3], corners0[0],
  //            corners1[1], corners1[2]) || lines_cross(corners0[0],
  //            corners0[1], corners1[2], corners1[3]) ||
  //            lines_cross(corners0[1], corners0[2], corners1[2], corners1[3])
  //            || lines_cross(corners0[2], corners0[3], corners1[2],
  //            corners1[3]) || lines_cross(corners0[3], corners0[0],
  //            corners1[2], corners1[3]) || lines_cross(corners0[0],
  //            corners0[1], corners1[3], corners1[0]) ||
  //            lines_cross(corners0[1], corners0[2], corners1[3], corners1[0])
  //            || lines_cross(corners0[2], corners0[3], corners1[3],
  //            corners1[0]) || lines_cross(corners0[3], corners0[0],
  //            corners1[3], corners1[0]) || (corners0[0][0] == corners1[0][0]
  //            &&
  //             corners0[0][1] == corners1[0][1] &&
  //             corners0[1][0] == corners1[1][0] &&
  //             corners0[1][1] == corners1[1][1] &&
  //             corners0[2][0] == corners1[2][0] &&
  //             corners0[2][1] == corners1[2][1] &&
  //             corners0[3][0] == corners1[3][0] &&
  //             corners0[3][1] == corners1[3][1])) {
  //          collide = true;
  //          break;
  //        }
  //      }
  //    }
  //
  //    if (!collide) {
  //      u32 min_x = out.squares[0].pos.x;
  //      u32 min_y = out.squares[0].pos.y;
  //      u32 max_x = out.squares[0].pos.x;
  //      u32 max_y = out.squares[0].pos.y;
  //      for (u32 i = 0; i < SQUARE_COUNT; ++i) {
  //        u32x2[4] corners = corners(out.squares[i]);
  //        min_x = min(min_x, corners[0].x);
  //        min_x = min(min_x, corners[1].x);
  //        min_x = min(min_x, corners[2].x);
  //        min_x = min(min_x, corners[3].x);
  //
  //        max_x = max(max_x, corners[0].x);
  //        max_x = max(max_x, corners[1].x);
  //        max_x = max(max_x, corners[2].x);
  //        max_x = max(max_x, corners[3].x);
  //
  //        min_y = min(min_y, corners[0].y);
  //        min_y = min(min_y, corners[1].y);
  //        min_y = min(min_y, corners[2].y);
  //        min_y = min(min_y, corners[3].y);
  //
  //        max_y = max(max_y, corners[0].y);
  //        max_y = max(max_y, corners[1].y);
  //        max_y = max(max_y, corners[2].y);
  //        max_y = max(max_y, corners[3].y);
  //      }
  //      out.size = max(max_x - min_x, max_y - min_y);
  //      if (out.size < best_out.size) {
  //        best_out = out;
  //      }
  //    }
  //
  //    for (square_index = 1;;) {
  //      out.squares[square_index].pos.x += 1;
  //      if (out.squares[square_index].pos.x != OFFSET + RANGE) {
  //        break;
  //      }
  //      out.squares[square_index].pos.x = OFFSET;
  //      out.squares[square_index].pos.y += 1;
  //      if (out.squares[square_index].pos.y != OFFSET + RANGE) {
  //        break;
  //      }
  //      out.squares[square_index].pos.y = OFFSET;
  //      out.squares[square_index].angle += 1;
  //      if (out.squares[square_index].angle != QUARTER_CIRCLE) {
  //        break;
  //      }
  //      out.squares[square_index].angle = 0;
  //      square_index += 1;
  //      if (square_index == SQUARE_COUNT) {
  //        break;
  //      }
  //    }
  //  }
  //
  //  const u32 flat_tid =
  //      tid.x + tid.y * THREAD_COUNT_X + tid.z * THREAD_COUNT_X *
  //      THREAD_COUNT_Y;
  //
  //  outputs[flat_tid] = best_out;
}
