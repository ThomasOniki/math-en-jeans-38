struct UniformData {};
ConstantBuffer<UniformData> ubo;

struct Output {
  float4 pos : SV_Position;
  uint8_t3 color : COLOR;
};

[shader("vertex")]
Output main(float2 pos: POSITION, uint8_t3 color: COLOR) {
  return { { pos, 0, 1 }, color };
}
