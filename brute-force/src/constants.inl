static const u32 SQUARE_COUNT = 3;

static const u32 UNIT = 8;
static const u32 QUARTER_CIRCLE = 4;

static const u32 OFFSET = UNIT * 2;
static const u32 RANGE = UNIT * SQUARE_COUNT;

static const u32 GROUP_SIZE_X = 1 << 3;
static const u32 GROUP_SIZE_Y = 1 << 3;
static const u32 GROUP_SIZE_Z = 1;

static const u32 THREAD_COUNT_X = RANGE;
static const u32 THREAD_COUNT_Y = RANGE;
static const u32 THREAD_COUNT_Z = QUARTER_CIRCLE;

static const u32 DISPATCH_SIZE_X = THREAD_COUNT_X / GROUP_SIZE_X;
static const u32 DISPATCH_SIZE_Y = THREAD_COUNT_Y / GROUP_SIZE_Y;
static const u32 DISPATCH_SIZE_Z = THREAD_COUNT_Z / GROUP_SIZE_Z;

/*
import math
c=int(input("Enter quarter circle angle range: "))
u=int(input("Enter unit: "))
m=1/c/2*math.pi
print("".join(f"{{{int(math.cos(a*m)*u)},{int(math.sin(a*m)*u)}}},"for a in
range(c)))
*/
static const u32x2 EDGES[QUARTER_CIRCLE] = {
    {8, 0},
    {7, 3},
    {5, 5},
    {3, 7},
};
