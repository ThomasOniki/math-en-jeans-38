typealias f32 = float32_t;
typealias u32 = uint32_t;
typealias i32 = int32_t;
typealias i32x2 = int32_t2;
typealias u32x3 = uint32_t3;

#include "../src/constants.inl"

struct Square {
  i32x2 pos;
  u32 angle;
};

struct Output {
  Square squares[SQUARE_COUNT];
  u32 size;
};

RWStructuredBuffer<Output> outputs;

i32x2[4] corners(Square square) {
  i32x2 edge1 = EDGES[square.angle];
  i32x2 edge2 = { -edge1[1], edge1[0] };

  return {
    square.pos,
    square.pos + edge1,
    square.pos + edge1 + edge2,
    square.pos + edge2,
  };
}

bool lines_cross(i32x2 a, i32x2 b, i32x2 c, i32x2 d) {
  if (a[0] == b[0] && c[0] == d[0]) {
    if (a[1] > b[1]) {
      i32x2 tmp = a;
      a = b;
      b = tmp;
    }
    if (c[1] > d[1]) {
      i32x2 tmp = c;
      c = d;
      d = tmp;
    }
    return a[1] <= d[1] && b[1] >= c[1];
  } else if (a[0] == b[0]) {
    const i32x2 diff = d - c;
    const i32 slope = (diff[1] << UNIT_SHIFT) / diff[0];
    const i32 y = (((a[0] - c[0]) * slope) >> UNIT_SHIFT) + c[1];
    if (a[1] < b[1]) {
      if (c[1] < d[1]) {
        return a[1] <= y && y <= b[1] && c[1] <= y && y <= d[1];
      } else {
        return a[1] <= y && y <= b[1] && d[1] <= y && y <= c[1];
      }
    } else {
      if (c[1] < d[1]) {
        return b[1] <= y && y <= a[1] && c[1] <= y && y <= d[1];
      } else {
        return b[1] <= y && y <= a[1] && d[1] <= y && y <= c[1];
      }
    }
  } else if (c[0] == d[0]) {
    const i32x2 diff = b - a;
    const i32 slope = (diff[1] << UNIT_SHIFT) / diff[0];
    const i32 y = (((c[0] - a[0]) * slope) >> UNIT_SHIFT) + a[1];
    if (c[1] < d[1]) {
      if (a[1] < b[1]) {
        return c[1] <= y && y <= d[1] && a[1] <= y && y <= b[1];
      } else {
        return c[1] <= y && y <= d[1] && b[1] <= y && y <= a[1];
      }
    } else {
      if (a[1] < b[1]) {
        return d[1] <= y && y <= c[1] && a[1] <= y && y <= b[1];
      } else {
        return d[1] <= y && y <= c[1] && b[1] <= y && y <= a[1];
      }
    }
  }

  if (a[0] > b[0]) {
    i32x2 tmp = a;
    a = b;
    b = tmp;
  }
  if (c[0] > d[0]) {
    i32x2 tmp = c;
    c = d;
    d = tmp;
  }

  const i32x2 diff_ab = b - a;
  const i32x2 diff_cd = d - c;
  const i32 slope_ab = (diff_ab[1] << UNIT_SHIFT) / diff_ab[0];
  const i32 slope_cd = (diff_cd[1] << UNIT_SHIFT) / diff_cd[0];

  if (slope_ab == slope_cd) {
    return false;
  }

  const i32 x =
      ((((a[0] * slope_ab - c[0] * slope_cd) >> UNIT_SHIFT) - a[1] + c[1])
       << UNIT_SHIFT) /
      (slope_ab - slope_cd);
  return a[0] <= x && x <= b[0] && c[0] <= x && x <= d[0];
}

bool check_collisions(Square[SQUARE_COUNT] squares) {
  for (u32 i = 0; i < SQUARE_COUNT - 1; ++i) {
    for (u32 j = i + 1; j < SQUARE_COUNT; ++j) {
      i32x2[4] corners0 = corners(squares[i]);
      i32x2[4] corners1 = corners(squares[j]);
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
        return true;
      }
    }
  }
  return false;
}

[shader("compute")]
[numthreads(GROUP_SIZE_X, GROUP_SIZE_Y, GROUP_SIZE_Z)]
void main(u32x3 tid: SV_DispatchThreadID) {
  Output out = {};

  out.squares[0].pos[0] = i32(tid[0]) - HALF_RANGE;
  out.squares[0].pos[1] = i32(tid[1]) - HALF_RANGE;
  out.squares[0].angle = tid[2];
  out.size = u32(-1);

  Output best_out = out;

  u32 square_index = 0;
  while (square_index != SQUARE_COUNT) {
    if (!check_collisions(out.squares)) {
      i32 min_x = out.squares[0].pos[0];
      i32 min_y = out.squares[0].pos[1];
      i32 max_x = out.squares[0].pos[0];
      i32 max_y = out.squares[0].pos[1];
      for (u32 i = 0; i < SQUARE_COUNT; ++i) {
        i32x2[4] cornersv = corners(out.squares[i]);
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
      out.size = u32(max(max_x - min_x, max_y - min_y));
      if (out.size < best_out.size) {
        best_out = out;
      }
    }

    for (square_index = 1;;) {
      out.squares[square_index].pos[0] += STEP;
      if (out.squares[square_index].pos[0] != HALF_RANGE) {
        break;
      }
      out.squares[square_index].pos[0] = -HALF_RANGE;
      out.squares[square_index].pos[1] += STEP;
      if (out.squares[square_index].pos[1] != HALF_RANGE) {
        break;
      }
      out.squares[square_index].pos[1] = -HALF_RANGE;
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

  outputs[flat_tid] = best_out;
}
