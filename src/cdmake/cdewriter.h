//--------------------------------------------------------------------------------------------------
// File		: cdewriter.h
// Desc		: CDEM.CDE の書き出し 
//--------------------------------------------------------------------------------------------------
#ifndef	__CDEWRITER_H__
#define	__CDEWRITER_H__

#include "common.h"
#include "cdelayout.h"
#include <string>
#include <vector>

// ビルド時刻 
struct CDE_STAMP {
	u32		year, month, day, hour, minute, second;
};

// CDE のバイト列を作る 
void CdeBuild(const std::vector<CDE_RECORD> &rec, const CDE_STAMP &stamp, std::vector<u8> *out);

// CDE のバイト列を読んでレコード列にする。失敗は false（理由は err）。
// チェック値が合わないときは true を返し、warn に理由を入れる 
bool CdeParse(const std::vector<u8> &bin, std::vector<CDE_RECORD> *rec, std::string *err, std::string *warn);

// 一覧を表示（EMTOC 風）
void CdePrint(const std::vector<CDE_RECORD> &rec, bool msf);

#endif	// __CDEWRITER_H__
