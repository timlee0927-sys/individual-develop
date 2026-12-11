#include "Particle.hlsli"

[maxvertexcount(4)]
void main(point GS_IN gin[1],inout TriangleStream<PS_IN> output)
{
 
    float3 center = gin[0].position;

    float3 beamDir = normalize(gin[0].param.xyz);

    float3 toCamera = normalize(cameraPosition.xyz - center);

    float3 side = cross(beamDir, toCamera);
    float sideLengthSq = dot(side, side);

    if (sideLengthSq < 0.000001f)
    {
        float3 helper = abs(beamDir.y) < 0.99f ? float3(0.0f, 1.0f, 0.0f) : float3(1.0f, 0.0f, 0.0f);
        side = cross(beamDir, helper);
    }

    side = normalize(side);

    float halfWidth = gin[0].size.x * 0.5f;
    float halfLength = gin[0].size.y * 0.5f;

    float3 tail = center - beamDir * halfLength;
    float3 head = center + beamDir * halfLength;

    float3 tailLeft = tail - side * halfWidth;
    float3 tailRight = tail + side * halfWidth;
    float3 headLeft = head - side * halfWidth;
    float3 headRight = head + side * halfWidth;

    float tailV = 1.0f;
    float headV = gin[0].param.w < -0.5f ? saturate(-gin[0].param.w - 1.0f) : 0.0f;

    PS_IN pout = (PS_IN) 0;
    pout.color = gin[0].color;

    pout.position = mul(float4(tailLeft, 1.0f), viewProjection);
    pout.texcoord = float2(0.0f, tailV);
    output.Append(pout);

    pout.position = mul(float4(tailRight, 1.0f), viewProjection);
    pout.texcoord = float2(1.0f, tailV);
    output.Append(pout);

    pout.position = mul(float4(headLeft, 1.0f), viewProjection);
    pout.texcoord = float2(0.0f, headV);
    output.Append(pout);

    pout.position = mul(float4(headRight, 1.0f), viewProjection);
    pout.texcoord = float2(1.0f, headV);
    output.Append(pout);

    output.RestartStrip();
}