//--------------------------------------------------------------------------------------------------
// File		: adp_common.h
// Desc		: ADPCM用共通定義 
//--------------------------------------------------------------------------------------------------
#ifndef	__ADP_COMMON_H__
#define	__ADP_COMMON_H__

#include "common.h"

// 処理用構造体 
struct ADP_STATE {
	s32	pcm_val;
	s32	scale_val;
	s32 scale_lv;
};

// 関数 
void ADP_Reset(ADP_STATE *state);
u8 ADP_Encode(ADP_STATE *state, const s16 input);
void ADP_Decode(ADP_STATE *state, s16 *outputs, const u16 input);


#endif	// __ADP_COMMON_H__
