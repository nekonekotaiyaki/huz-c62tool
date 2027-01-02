//--------------------------------------------------------------------------------------------------
// File		: strip.h
// Desc		: 三角形を、帯（トライアングルストリップ）につなぐ
//--------------------------------------------------------------------------------------------------
#ifndef	__MODELCONV_STRIP_H__
#define	__MODELCONV_STRIP_H__

#include "common.h"
#include <vector>

typedef std::vector<u32>	STRIP;		// 頂点の番号。2つ目までが始まりで、あとは1つで三角形が1枚増える

// 三角形（頂点の番号が3つずつ）を、帯につなぐ。1本は vertexMax 個まで。向き（表裏）は変わらない
void stripBuild(std::vector<STRIP> *out, const std::vector<u32> &triangles, s32 vertexMax);

#endif	// __MODELCONV_STRIP_H__
