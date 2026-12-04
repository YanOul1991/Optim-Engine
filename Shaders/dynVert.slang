struct VSInput {
  float2 inPosition : POSITION0;
  float3 inColor    : TEXCOORD0;
}

struct VSOutput {
  float4 pos   : SV_Position;
  float3 color : TEXCOORD0;
}

[shader("vertex")]
VSOutput VertexMain(VSInput input) 
{
  VSOutput output;
  output.pos = float4(input.inPosition, 0.0, 1.0);
  output.color = input.inColor;
  return output;
}

[shader("fragment")]
float4 FragmentMain(VSOutput vertIn) : SV_Target 
{
  return float4(vertIn.color, 1.0);
}