#include "FilterFunctions.hlsli"


#define	UNIT_RB_01  //	ラジアルブラー
#define	UNIT_RB_02  //	ブラーマスク
#define	UNIT_VN_01	//	ヴィネット
#define	UNIT_VN_02	//	アイリス処理
#define	UNIT_GN_01	//	グリッチノイズ処理
#define	UNIT_GN_02	//	グリッチノイズの色収差
#define	UNIT_GN_03	//	グリッチノイズの色ノイズ

struct VS_OUT
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float2 texcoord : TEXCOORD;
};

cbuffer CBFinalpass : register(b0)
{
	//	色調補正情報
    float cg_hueShift; //	色相調整
    float cg_saturation; //	彩度調整
    float cg_brightness; //	明度調整
    float cg_dummy;

#if	defined( UNIT_RB_01 )
	//	ラジアルブラー情報
    float rb_radius; //	ブラーの半径
    int rb_samplingCount; //	サンプルカウント
    float2 rb_center; //	ブラーの中心点

#if defined( UNIT_RB_02 )
    float rb_mask_radius;
    float3 rb_dummy;
#endif  //  defined( UNIT_RB_02 )
    
#endif	//	defined( UNIT_RB_01 )
	
#if	defined( UNIT_VN_01 )
	//	ヴィネット情報
    float4 vn_color;
    float2 vn_center;
    float vn_intensity;
    float vn_smoothness;

    float vn_rounded;
    float vn_roundness;
    float vn_iris;
    float vn_dummy;
#endif	//	defined( UNIT_VN_01 )
	
#if	defined( UNIT_GN_01 )
	//	グリッチノイズ情報
    float gn_intensity;
    float gn_time;
    float2 gn_dummy;

    float gn_base_intensity;
    float gn_base_fps;
    float2 gn_base_amount;

    float gn_ca_intensity;
    float3 gn_ca_color_factor;
    float gn_ca_fps;
    float3 gn_ca_dummy;

    float gn_cs_intensity;
    float gn_cs_dummy;
    float2 gn_cs_size;
#endif	//	defined( UNIT_GN_01 )
};
