//--------------------------------------------------------------------------------------------------
// File		: adpcmenc.cpp
// Desc		: adpcmエンコーダー 
//--------------------------------------------------------------------------------------------------
#include "adpcmenc.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

//--------------------------------------------------------------------------------------------------
// AdpcmEncoder
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AdpcmEncoder::AdpcmEncoder()
{
}
//--------------------------------------------------------------------------------------------------
// ~AdpcmEncoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AdpcmEncoder::~AdpcmEncoder()
{
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: エンコード実行 
// Param	: エンコードデータを受け取るポインタへのポインタ  
//			: エンコード後のサイズ 
//			: PCMデータ（16bitのみ） 
//			: PCMサイズ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpcmEncoder::exec(void **destBuff, u32 *destSize, const s16 *srcBuff, u32 srcSize)
{
	// サイズは切り上げ＋２バイトアライメント 
	//u32 size = (u32)ceilf(srcSize / 4.0f);
	u32 size = (srcSize + 3) / 4;
	size = (size + 1) & ~1; 

	// メモリ確保 
	u8 *outBuff = new u8[size];
	*destBuff = (void*)outBuff;
	*destSize = size;

	// クリア 
	memset(outBuff, 0, size);

	// エンコード 
	Encode(outBuff, srcBuff, srcSize);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Encode
// Desc		: 実処理 
// Param	: 書き込み先ポインタ 
//			: 読み込み元ポインタ 
//			: デーサイズ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpcmEncoder::Encode(u8 *adp, const s16 *pcm, u32 pcm_size)
{
	// リセット 
	ADP_STATE adpState;
	ADP_Reset(&adpState);

	// 処理 
	s32 num = pcm_size / sizeof(u16);
	s32 write = 0;
	u8 buff_sample = 0;
	for (s32 i = 0; i < num; i++) {

		// エンコード 
		u8 adp_val = ADP_Encode(&adpState, *pcm);
		pcm++;

		// 書き込み 
		if (write) {
			*adp++ = buff_sample | ((adp_val & 0xf) << 4);
		}
		else {
			buff_sample = (adp_val & 0xf);
		}
		write ^= 1;
	}

#if 0
	// PCM値 圧縮前のPCMデータ 12BITオフセットバイナリコード
	// 中間演算精度 18BIT（小数点以下3BIT）
	// 下位BITについては切り捨て

	static const s32 min_pcm_val = 0;
	static const s32 max_pcm_val = FIXED_FROM_F(4095.875f);

	s32 num = pcm_size / sizeof(u16);

	// リセット解除後の演算は、この値より始まります。
	// PCM値 [P(N)] 200H
	// スケール値 [S(N)] 16
	// スケールレベル [S'(N)] 0
	s32 pcm_val = FIXED_FROM_I(0x200);
	s32 scale_val = FIXED_FROM_I(16);
	s32 scale_lv = 0;

	// 処理 
	s32 write = 0;
	u8 buff_sample = 0;
	for (s32 i = 0; i < num; i++) {

		// 取り出し 
		// 正の値で処理するためにオフセットする 
#if 1
		// 中心を0x200とおいて計算する 
		s32 sample = (*pcm >> 4) + 0x200;
		sample = CLAMP(sample, 0, 4095);
#else
		// 16bit → 12bit
		s32 sample_16bit = (int)(*pcm) + 32768;	// -32768～+32767 → 0?65535
		s32 sample_12bit = sample_16bit >> 4;	// 0?65535 → 0?4095
		s32 sample = CLAMP(sample_12bit, 0, 4095);
#endif
		//s32 sample = (*pcm + (0xffff >> 2)) >> 4;	// 12bit化を無理やり 
		pcm++;

		// エンコード 
		u8 adp_val;
		{
			s32 sign, dt, A;

			// 差分 
			// dt = P(N) - P(N-1)
			// P(N)   :(N)時点での入力データ 
			// P(N-1) :(N-1)時点での伸張データ 
			dt = FIXED_FROM_I(sample) - pcm_val;
			sign = (dt < 0);
			
			// dt' 
			// 符号なし
			dt = abs(dt);

			// ADPCM値 
			// A(N) = (dt' * 8) / S(N-1) - 1
			// 上記計算においてA（N）は、小数点以下も算出し、最後に四捨五入してください。
			//［有効桁数小数点以下３桁、小数点以下第１位を四捨五入］
			adp_val = (sign << 3);
			A = FIXED_DIV(FIXED_MUL(dt, FIXED_FROM_I(8)), scale_val) - FIXED_ONE;
			A = FIXED_TO_I(FIXED_ROUND(A));
			A = CLAMP(A, 0, 7);
			adp_val |= (A & 0x7);
			
			// 伸張 
			// dt = (変化量 * S(N-1)) / 8
			// ADPCM伸張におけるdt´を算出する際に小数点以下は全て残して計算してください。
			// ［有効桁数小数点以下３桁］
			// また、伸張データは、 Max=4095.875、Min=0となり、
			// Max値を上回る場合、Min値を下回る場合は前記の値となります。
			dt = FIXED_DIV(FIXED_MUL(FIXED_FROM_I(ADP_DeltaTable[adp_val]), scale_val), FIXED_FORM_I(8));
			pcm_val += dt;
			pcm_val = CLAMP(pcm_val, min_pcm_val, max_pcm_val);

			// パラメータ更新 
			scale_lv += ADP_ScaleStepTable[adp_val & 0x7];
			scale_lv = CLAMP(scale_lv, 0, 48);
			scale_val = FIXED_FROM_I(ADP_ScaleTable[scale_lv]);
		}
		
		// 書き込み 
		if (write) {
			*adp++ = buff_sample | ((adp_val & 0xf) << 4);
		}
		else {
			buff_sample = (adp_val & 0xf);
		}
		write ^= 1;
	}
#endif
}


