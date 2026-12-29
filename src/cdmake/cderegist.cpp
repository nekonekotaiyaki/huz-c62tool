//--------------------------------------------------------------------------------------------------
// File		: cderegist.cpp
// Desc		: 登録ブロック（REGIST.BIN）
//			: 起動できる CD の、データトラックの先頭 1 セクターに置く。この次に、INFO.BIN（インフォメーションブロック）が続く。
//			: 中身は、このプロジェクト独自のもの。huz-c62env の BIOS の ROM が、これが入っている CD だけを起動する。
//			:   +0000  識別文字列（64 バイト。余りは 0）
//			:   +0040  著作権表示（64 バイト。余りは 0）
//			:   +0080〜 0 で埋める（2048 バイトまで）
//--------------------------------------------------------------------------------------------------
#include "cderegist.h"
#include <string.h>

#define	REGIST_SIZE				(2048)
#define	REGIST_ID_OFFSET		(0x00)
#define	REGIST_COPYRIGHT_OFFSET	(0x40)

// 変えるときは、huz-c62env の src/rom/cd/disc.c も同じにすること 
static const char REGIST_ID[] = "Huz on HuC62 chipset Emulation System";
static const char REGIST_COPYRIGHT[] = "(C)2026 Huz Project";

//--------------------------------------------------------------------------------------------------
// CdeRegistBuild
// Desc		: 登録ブロックを作る 
// Param	: 出力 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CdeRegistBuild(std::vector<u8> *out)
{
	out->assign(REGIST_SIZE, 0);
	memcpy(&(*out)[REGIST_ID_OFFSET], REGIST_ID, sizeof(REGIST_ID) - 1);
	memcpy(&(*out)[REGIST_COPYRIGHT_OFFSET], REGIST_COPYRIGHT, sizeof(REGIST_COPYRIGHT) - 1);
}
