static const u32 SQUARE_COUNT = 3;

static const u32 QUARTER_CIRCLE = 8;

static const i32 UNIT_SHIFT = 12;
static const i32 UNIT = 1 << UNIT_SHIFT; // 4096
static const i32 STEP = UNIT / 4;
static const u32 RANGE = UNIT * SQUARE_COUNT;
static const i32 HALF_RANGE = RANGE / 2;

static const u32 GROUP_SIZE_X = QUARTER_CIRCLE;
static const u32 GROUP_SIZE_Y = QUARTER_CIRCLE;
static const u32 GROUP_SIZE_Z = QUARTER_CIRCLE;

static const u32 DISPATCH_SIZE_X = RANGE / STEP;
static const u32 DISPATCH_SIZE_Y = RANGE / STEP;
static const u32 DISPATCH_SIZE_Z = RANGE / STEP;

static const u32 THREAD_COUNT_X = DISPATCH_SIZE_X * GROUP_SIZE_X;
static const u32 THREAD_COUNT_Y = DISPATCH_SIZE_Y * GROUP_SIZE_Y;
static const u32 THREAD_COUNT_Z = DISPATCH_SIZE_Z * GROUP_SIZE_Z;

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
