// 平行光源情報
struct DirectionalLightData
{
    float4 direction; // 向き
    float4 color; // 色
};

// 点光源情報
struct PointLightData
{
    float4 position; // 座標
    float4 color; // 色
    float range; // 範囲
    float3 dummy;
};

// 点光源の最大数
static const int PointLightMax = 32;

// スポットライト情報
struct SpotLightData
{
    float4 position; // 座標
    float4 direction; // 向き
    float4 color; // 色
    float range; // 範囲
    float innerCorn;
    float outerCorn;
    float dummy;
};

// スポットライトの最大数
static const int SpotLightMax = 32;

// 半球ライト
struct hemisphere_lights
{
    float4 sky_color;
    float4 ground_color;
    float weight;
    float3 dummy;
};