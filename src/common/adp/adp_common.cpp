//--------------------------------------------------------------------------------------------------
// File		: adp_common.h
// Desc		: ADPCM用共通 
//--------------------------------------------------------------------------------------------------
#include "adp_common.h"
#include <stdio.h>
#include <math.h>

// val, min, max
#define	CLAMP(a, b, c)		(((a) < (b)) ? (b) : (((a) > (c)) ? (c) : (a)))
#define CUTOFF(x, a, b)		(((x) > (a) && (x) < (b)) ? 0 : (x))

// fixed pos32
#define	FIXED_SHIFT			(3)
#define	FIXED_HALF			(1 << (FIXED_SHIFT-1))
#define	FIXED_ONE			(1 << FIXED_SHIFT)
#define	FIXED_MUL(a,b)		(((a) * (b)) >> FIXED_SHIFT)
#define	FIXED_DIV(a, b)		(((a) << FIXED_SHIFT) / (b))
#define	FIXED_ROUND(val)	(((val) >= 0) ? (val) + FIXED_HALF : (val) - FIXED_HALF)
#define	FIXED_FROM_F(val)	((s32)roundf((val) * (float)FIXED_ONE))
#define	FIXED_FROM_I(val)	((s32)((val) << FIXED_SHIFT))
#define	FIXED_TO_F(val)		((float)(val) / (float)FIXED_ONE)
#define	FIXED_TO_I(val)		((s32)((val) >> FIXED_SHIFT))

// 無音のときのPCM値（12bit、0-4095）
#define	ADP_PCM_CENTER		(0x800)

// ADPCM 12bit化後のボリューム範囲 
static const s32 ADP_MinPcmVal = 0;
static const s32 ADP_MaxPcmVal = FIXED_FROM_F(4095.875f);

// ADPCM スケールテーブル 
static const s32 ADP_ScaleTable[49] = {
	  16,  17,  19,  21,  23,  25,  28,  31,
	  34,  37,  41,  45,  50,  55,  60,  66,
	  73,  80,  88,  97, 107, 118, 130, 143,
	 157, 173, 190, 209, 230, 253, 279, 307,
	 337, 371, 408, 449, 494, 544, 598, 658,
	 724, 796, 876, 963,1060,1166,1282,1411,
	1552,
};
// ADPCM 変化量テーブル 
static const s32 ADP_DeltaTable[16] = {
	 1, 2, 3, 4, 5, 6, 7, 8,
	-1,-2,-3,-4,-5,-6,-7,-8,
};
static const s32 ADP_ScaleStepTable[8] = {
	-1, -1, -1, -1, 2, 4, 6, 8,
};

// 実デコード処理 
static inline s16 DecodeInternal(ADP_STATE* state, u8 adp_val)
{
	// dt'=(A(N)+1)×S(N-1)÷8
	//	↓
	// dt'= 変化量 ×S(N-1)÷8
	// となり、スケールの1LSB分に対して、
	// 変化量をかけることにより差分を求めます。
	
	// 伸張 
	// dt = (変化量 * S(N-1)) / 8
	// ADPCM伸張におけるdt´を算出する際に小数点以下は全て残して計算してください。
	// ［有効桁数小数点以下３桁］
	// また、伸張データは、 Max=4095.875、Min=0となり、
	// Max値を上回る場合、Min値を下回る場合は前記の値となります。
	s32 scaled_delta = FIXED_MUL(FIXED_FROM_I(ADP_DeltaTable[adp_val]), state->scale_val);
	s32 dt = FIXED_DIV(scaled_delta, FIXED_FROM_I(8));
	state->pcm_val = state->pcm_val + dt;
	state->pcm_val = CLAMP(state->pcm_val, ADP_MinPcmVal, ADP_MaxPcmVal);
				
	// パラメータ更新 
	state->scale_lv += ADP_ScaleStepTable[adp_val & 0x7];
	state->scale_lv = CLAMP(state->scale_lv, 0, 48);
	state->scale_val = FIXED_FROM_I(ADP_ScaleTable[state->scale_lv]);

	/*
    printf("adp_val=%x dt=%d pcm=%d scale_lv=%d\n",
        adp_val, FIXED_TO_I(dt), FIXED_TO_I(state->pcm_val), state->scale_lv);
	*/

	s32 val_12bit = FIXED_TO_I(state->pcm_val);		// 0-4095
	s32 output = (val_12bit - ADP_PCM_CENTER) * 16;	// 無音を0に、12bitから16bitへ 
	output = CUTOFF(output, -64, 64);				// 微小振動ノイズを除去
	output = CLAMP(output, -32768, 32767);			// 16bitクリップ 
	return ((s16)output);	
}

//--------------------------------------------------------------------------------------------------
// ADP_Reset
// Desc		: ステートをリセットする 
// Param	: APD_STATE*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void ADP_Reset(ADP_STATE *state)
{
	// リセット解除後の演算は、この値より始まります。
	// PCM値 [P(N)] 800H（12BITとしたときの値。範囲は000H-FFFH）
	// スケール値 [S(N)] 16
	// スケールレベル [S'(N)] 0
	// マニュアルのソフトリセットの説明には200Hとあるが、「PCM値算出上の制限」の初期値は800H。
	// 200Hは、10BITで数えた真ん中（800H>>2）と考えられる 
	state->pcm_val = FIXED_FROM_I(ADP_PCM_CENTER);
	state->scale_val = FIXED_FROM_I(16);
	state->scale_lv = 0;
}
//--------------------------------------------------------------------------------------------------
// ADP_Encode
// Desc		: 入力サンプルをエンコードする 
// Param	: APD_STATE*
//			: 入力サンプル（符号付き16bit PCM） 
// Return	: デコード済ADPCM 4bit 
//--------------------------------------------------------------------------------------------------
u8 ADP_Encode(ADP_STATE *state, const s16 input)
{
	// 取り出し 
	// 正の値で処理するためにオフセットする 
	// 16bit → 12bit（-32768～+32767 → 0-4095）
	s32 sample = (input >> 4) + ADP_PCM_CENTER;
	sample = CLAMP(sample, 0, 4095);

	// エンコード 
	u8 adp_val = 0;
	{
		s32 sign, dt, A;

		// 差分 
		// dt = P(N) - P(N-1)
		// P(N)   :(N)時点での入力データ 
		// P(N-1) :(N-1)時点での伸張データ 
		dt = FIXED_FROM_I(sample) - state->pcm_val;
		sign = (dt < 0);
			
		// dt' 
		// 符号なし
		dt = abs(dt);

		// ADPCM値 
		// A(N) = (dt' * 8) / S(N-1) - 1
		// 上記計算においてA（N）は、小数点以下も算出し、最後に四捨五入してください。
		//［有効桁数小数点以下３桁、小数点以下第１位を四捨五入］
		adp_val = (sign << 3);
		A = FIXED_DIV(FIXED_MUL(dt, FIXED_FROM_I(8)), state->scale_val) - FIXED_ONE;
		A = FIXED_TO_I(FIXED_ROUND(A));
		A = CLAMP(A, 0, 7);
		adp_val |= (A & 0x7);
			
		// 伸張 
		// dt = (変化量 * S(N-1)) / 8
		// ADPCM伸張におけるdt´を算出する際に小数点以下は全て残して計算してください。
		// ［有効桁数小数点以下３桁］
		// また、伸張データは、 Max=4095.875、Min=0となり、
		// Max値を上回る場合、Min値を下回る場合は前記の値となります。
		s32 delta = FIXED_FROM_I(ADP_DeltaTable[adp_val]);
		dt = FIXED_DIV(FIXED_MUL(delta, state->scale_val), FIXED_FROM_I(8));
		state->pcm_val += dt;
		state->pcm_val = CLAMP(state->pcm_val, ADP_MinPcmVal, ADP_MaxPcmVal);

		// パラメータ更新 
		state->scale_lv += ADP_ScaleStepTable[adp_val & 0x7];
		state->scale_lv = CLAMP(state->scale_lv, 0, 48);
		state->scale_val = FIXED_FROM_I(ADP_ScaleTable[state->scale_lv]);
	}
	return (adp_val & 0xf);
}
//--------------------------------------------------------------------------------------------------
// ADP_Decode
// Desc		: 入力サンプルをデコードする 
// Param	: APD_STATE*
//			: 出力先バッファ（符号付き16bit 4サンプル分） 
//			: 入力サンプル（ADPCM 4サンプル分） 
// Return	: デコード済ADPCM 4bit 
//--------------------------------------------------------------------------------------------------
void ADP_Decode(ADP_STATE *state, s16 *outputs, const u16 input)
{
	// 4bit取り出す 
	outputs[0] = DecodeInternal(state, (input >>  0) & 0xf);
	outputs[1] = DecodeInternal(state, (input >>  4) & 0xf);
	outputs[2] = DecodeInternal(state, (input >>  8) & 0xf);
	outputs[3] = DecodeInternal(state, (input >> 12) & 0xf);
}

