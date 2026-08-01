//--------------------------------------------------------------------------------------------------
// File		: cmd_common.h
// Desc		: コマンド処理共通 
//--------------------------------------------------------------------------------------------------
#ifndef	__CMD_COMMON_H__
#define	__CMD_COMMON_H__

#include "common.h"
#include <string>

s32 ExtractAudioToAdp(
	const std::string &inputfile,
	s32 sampleType,
	s32 line,
	const std::string &outBase,
	s32 *outChannels);

s32 ExtractVideoToRmpv(
	const std::string &inputfile,
	s32 bpp,
	s32 frameRate,
	s32 qc,
	const std::string &outRmpvFile,
	const std::string &clutBase,
	u16 *outWidth,
	u16 *outHeight);

#endif	// __CMD_COMMON_H__
