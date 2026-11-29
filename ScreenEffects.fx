// Warning: shader model 2, the pre-transformed quads have no vs_3_0 to go with ps_3_0.
#define BLUR_SAMPLES 8

texture tSource;
float4 vThreshold;
float2 vSampleOffsets[BLUR_SAMPLES];
float fSampleWeights[BLUR_SAMPLES];
float fIntensity;

sampler sSource = sampler_state
{
  Texture = <tSource>;
  MipFilter = NONE;
  MinFilter = LINEAR;
  MagFilter = LINEAR;
  AddressU = CLAMP;
  AddressV = CLAMP;
};

float4 thresholdPS(float2 uv : TEXCOORD0) : COLOR0
{
  return float4(saturate(tex2D(sSource, uv).rgb - vThreshold.rgb), 1.0f);
}

float4 blurPS(float2 uv : TEXCOORD0) : COLOR0
{
  float3 sum = 0;
  for(int index = 0; index < BLUR_SAMPLES; ++index)
    sum += tex2D(sSource, uv + vSampleOffsets[index]).rgb * fSampleWeights[index];
  return float4(sum, 1.0f);
}

float4 scalePS(float2 uv : TEXCOORD0) : COLOR0
{
  return float4(tex2D(sSource, uv).rgb * fIntensity, 1.0f);
}

// Warning: the passes must state all of these, culling would otherwise discard the quads.
technique Threshold
{
  pass P0
  {
    PixelShader = compile ps_2_0 thresholdPS();
    CullMode = None;
    ZEnable = False;
    StencilEnable = False;
    AlphaBlendEnable = False;
  }
}
technique Blur
{
  pass P0
  {
    PixelShader = compile ps_2_0 blurPS();
    CullMode = None;
    ZEnable = False;
    StencilEnable = False;
    AlphaBlendEnable = False;
  }
}
technique Scale
{
  pass P0
  {
    PixelShader = compile ps_2_0 scalePS();
    CullMode = None;
    ZEnable = False;
    StencilEnable = False;
    AlphaBlendEnable = True;
    BlendOp = Add;
    SrcBlend = One;
    DestBlend = BlendFactor;   // set by the application
  }
}
