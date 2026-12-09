struct Output {
  float4 pos : SV_Position;
};

ConstantBuffer<float32_t> aspect_ratio;

[shader("vertex")]
Output main(float2 pos: POSITION) {
  pos.y *= aspect_ratio.x;
  return { { pos, 0, 1 } };
}
