//--------------------------------------------------------------------------------------------------
// File		: cmd_common.h
// Desc		: コマンド処理共通 
//--------------------------------------------------------------------------------------------------
#ifndef	__CMD_COMMON_H__
#define	__CMD_COMMON_H__

#include "common.h"
#include <string>

s32 LoadAndConvertWav(
	const std::string &inputfile,
	u32 sampleRate,
	u32 format,
	u8 **outPcm,
	u32 *outSize);

#endif	// __CMD_COMMON_H__
