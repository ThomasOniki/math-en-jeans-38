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

i32x2[5] corners(Square square) {
  i32x2 edge1 = EDGES[square.angle];
  i32x2 edge2 = { -edge1[1], edge1[0] };

  return {
    square.pos,         square.pos + edge1, square.pos + edge1 + edge2,
    square.pos + edge2, square.pos,
  };
}

bool lines_cross(i32x2 a, i32x2 b, i32x2 c, i32x2 d) {
  bool ab_x_eq = a[0] == b[0];
  bool cd_x_eq = c[0] == d[0];

  if (ab_x_eq || cd_x_eq) {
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
    if (ab_x_eq && cd_x_eq) {
      return a[1] <= d[1] && b[1] >= c[1];
    } else if (ab_x_eq) {
      const i32x2 diff = d - c;
      const i32 slope = (diff[1] << UNIT_SHIFT) / diff[0];
      const i32 y = (((a[0] - c[0]) * slope) >> UNIT_SHIFT) + c[1];
      return a[1] <= y && y <= b[1] && c[1] <= y && y <= d[1];
    } else {
      const i32x2 diff = b - a;
      const i32 slope = (diff[1] << UNIT_SHIFT) / diff[0];
      const i32 y = (((c[0] - a[0]) * slope) >> UNIT_SHIFT) + a[1];
      return a[1] <= y && y <= b[1] && c[1] <= y && y <= d[1];
    }
  }

  const i32x2 diff_ab = b - a;
  const i32x2 diff_cd = d - c;
  const i32 slope_ab = (diff_ab[1] << UNIT_SHIFT) / diff_ab[0];
  const i32 slope_cd = (diff_cd[1] << UNIT_SHIFT) / diff_cd[0];

  if (slope_ab == slope_cd) {
    return false;
  }

  if (a[0] > b[0]) {
    i32x2 tmp = a;
    a = b;
    b = tmp;
  }

  const i32 x =
      ((((a[0] * slope_ab - c[0] * slope_cd) >> UNIT_SHIFT) - a[1] + c[1])
       << UNIT_SHIFT) /
      (slope_ab - slope_cd);
  if (c[0] <= d[0]) {
    return a[0] <= x && x <= b[0] && c[0] <= x && x <= d[0];
  }
  return a[0] <= x && x <= b[0] && d[0] <= x && x <= c[0];
}

bool check_collisions(Square[SQUARE_COUNT] squares) {
  for (u32 i = 0; i < SQUARE_COUNT - 1; ++i) {
    i32x2[5] corners0 = corners(squares[i]);
    for (u32 j = i + 1; j < SQUARE_COUNT; ++j) {
      i32x2[5] corners1 = corners(squares[j]);

      for (u32 k = 0; k < 4; ++k) {
        for (u32 l = 0; l < 4; ++l) {
          if (lines_cross(corners0[k], corners0[k + 1], corners1[l],
                          corners1[l + 1])) {
            return true;
          }
        }
      }
    }
  }

  return false;
}

[shader("compute")]
[numthreads(GROUP_SIZE_X, GROUP_SIZE_Y, GROUP_SIZE_Z)]
void main(u32x3 tid: SV_GroupThreadID, u32x3 group: SV_GroupID,
          u32x3 dtid: SV_DispatchThreadID) {
  Output out = {};

  out.squares[0].pos[0] = i32(tid[0]) * STEP - HALF_RANGE;
  out.squares[1].pos[0] = i32(tid[1]) * STEP - HALF_RANGE;
  out.squares[2].pos[0] = i32(tid[2]) * STEP - HALF_RANGE;

  out.squares[0].angle = group[0];
  out.squares[1].angle = group[1];
  out.squares[2].angle = group[2];

  out.size = u32(-1);

  Output best_out = out;

  for (i32 y0 = -HALF_RANGE; y0 < HALF_RANGE; y0 += STEP) {
    out.squares[0].pos[1] = y0;
    for (i32 y1 = -HALF_RANGE; y1 < HALF_RANGE; y1 += STEP) {
      out.squares[1].pos[1] = y1;
      for (i32 y2 = -HALF_RANGE; y2 < HALF_RANGE; y2 += STEP) {
        out.squares[2].pos[1] = y2;

        if (!check_collisions(out.squares)) {
          i32 min_x = out.squares[0].pos[0];
          i32 min_y = out.squares[0].pos[1];
          i32 max_x = out.squares[0].pos[0];
          i32 max_y = out.squares[0].pos[1];
          for (u32 i = 0; i < SQUARE_COUNT; ++i) {
            i32x2[5] cornersv = corners(out.squares[i]);

            for (u32 x = 0; x < 4; ++x) {
              if (cornersv[x][0] > max_x) {
                max_x = cornersv[x][0];
              }
              if (cornersv[x][0] < min_x) {
                min_x = cornersv[x][0];
              }
              if (cornersv[x][1] > max_y) {
                max_y = cornersv[x][1];
              }
              if (cornersv[x][1] < min_y) {
                min_y = cornersv[x][1];
              }
            }
          }
          out.size = u32(max(max_x - min_x, max_y - min_y));
          if (out.size < best_out.size) {
            best_out = out;
          }
        }
      }
    }
  }

  outputs[dtid[0] + dtid[1] * THREAD_COUNT_X +
          dtid[2] * THREAD_COUNT_X * THREAD_COUNT_Y] = best_out;
}
