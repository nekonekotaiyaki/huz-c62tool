//--------------------------------------------------------------------------------------------------
// File		: cmd_common.h
// Desc		: コマンド処理共通 
//--------------------------------------------------------------------------------------------------
#ifndef	__CMD_COMMON_H__
#define	__CMD_COMMON_H__

#include "common.h"
#include "image.h"
#include "clut.h"
#include <string>
#include <vector>
#include <stdio.h>

#define MAXFILES 32

s32 LoadBmp(const char *path, Image **image, Clut **clut);
void BuildOutputFiles(const std::vector<std::string> &inputs, std::vector<std::string> &outputs);
s32 ExpandIndirectFile(const char *path, std::vector<std::string> &files);
s32 CollectInputFiles(const char * const *rawFiles, s32 count, std::vector<std::string> &inputs);

#endif	// __CMD_COMMON_H__
