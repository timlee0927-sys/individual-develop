#ifndef PHASE2_DAMAGE_HLSLI
#define PHASE2_DAMAGE_HLSLI

float2 Phase2Hash22(float2 p)
{
    float2 h = float2(dot(p, float2(127.1f, 311.7f)),
                      dot(p, float2(269.5f, 183.3f)));
    return frac(sin(h) * 43758.5453f);
}

float Phase2ValueNoise(float2 p)
{
    float2 cell = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0f - 2.0f * f);
    float a = Phase2Hash22(cell).x;
    float b = Phase2Hash22(cell + float2(1, 0)).x;
    float c = Phase2Hash22(cell + float2(0, 1)).x;
    float d = Phase2Hash22(cell + float2(1, 1)).x;
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float Phase2CrackEdgeDistance(float2 p)
{
    float2 cell = floor(p);
    float2 f = frac(p);
    float nearestSquared = 100.0f;
    float2 nearest = float2(0, 0);

    [unroll]
    for (int y = -1; y <= 1; ++y)
    {
        [unroll]
        for (int x = -1; x <= 1; ++x)
        {
            float2 offset = float2(x, y);
            float2 seed = 0.5f + 0.80f * (Phase2Hash22(cell + offset) - 0.5f);
            float2 v = offset + seed - f;
            float distanceSquared = dot(v, v);
            if (distanceSquared < nearestSquared)
            {
                nearestSquared = distanceSquared;
                nearest = v;
            }
        }
    }

    float edge = 100.0f;
    [unroll]
    for (int y2 = -1; y2 <= 1; ++y2)
    {
        [unroll]
        for (int x2 = -1; x2 <= 1; ++x2)
        {
            float2 offset = float2(x2, y2);
            float2 seed = 0.5f + 0.80f * (Phase2Hash22(cell + offset) - 0.5f);
            float2 v = offset + seed - f;
            float2 difference = v - nearest;
            float lengthSquared = dot(difference, difference);
            if (lengthSquared > 0.00001f)
            {
                float candidate = dot((v + nearest) * 0.5f,
                    difference * rsqrt(lengthSquared));
                edge = min(edge, candidate);
            }
        }
    }
    return max(edge, 0.0f);
}

float2 Phase2CrackMasks(float2 uv, float scale, float width, float coverage)
{
    float2 p = uv * max(scale, 0.5f);
    float2 warp = float2(Phase2ValueNoise(p * 0.75f + float2(4.1f, 9.3f)),
                        Phase2ValueNoise(p * 0.75f + float2(13.7f, 2.6f)));
    p += (warp - 0.5f) * 0.45f;

    float edge = Phase2CrackEdgeDistance(p);
    float aa = max(fwidth(edge), 0.0005f);
    float w = clamp(width, 0.002f, 0.12f);
    float rim = 1.0f - smoothstep(w * 1.8f - aa, w * 1.8f + aa, edge);
    float core = 1.0f - smoothstep(w * 0.45f - aa, w * 0.45f + aa, edge);

    float patchNoise = Phase2ValueNoise(uv * 4.3f + float2(17.3f, 5.9f));
    float cutoff = lerp(1.15f, -0.15f, saturate(coverage));
    float patch = smoothstep(cutoff - 0.12f, cutoff + 0.12f, patchNoise);
    return saturate(float2(rim, core) * patch);
}
#endif