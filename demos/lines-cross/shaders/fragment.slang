struct UniformData {};
ConstantBuffer<UniformData> ubo;

[shader("fragment")]
float4 main(uint8_t3 color: COLOR) { return { float32_t3(color) / 255, 1 }; }
