//--------------------------------------------------------------------------------------------------
// File		: cderegist.h
// Desc		: 登録ブロック（REGIST.BIN）
//--------------------------------------------------------------------------------------------------
#ifndef	__CDEREGIST_H__
#define	__CDEREGIST_H__

#include "common.h"
#include <vector>

// 登録ブロックを作る。大きさは 1 セクター 
void CdeRegistBuild(std::vector<u8> *out);

#endif	// __CDEREGIST_H__
