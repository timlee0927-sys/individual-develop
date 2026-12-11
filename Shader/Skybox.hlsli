struct VS_OUT
{
    float4 position : SV_Position;
    float4 color : COLOR;
    float2 texcoord : TEXCOORD;
    float4 world_position : WORLD_POSITION;
};

cbuffer SCENE_CONSTANT_BUFFER : register(b0)
{
    row_major float4x4 view_projection;
    float4 camera_position;
}

cbuffer SKYMAP_CONTANT_BUUFER : register(b1)
{
    row_major float4x4 inverse_view_projection;
    float Exposure;
    int ToneMappings;
    float Gamma;
    float dummy;
}