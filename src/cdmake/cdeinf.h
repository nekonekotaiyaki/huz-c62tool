//--------------------------------------------------------------------------------------------------
// File		: cdeinf.h
// Desc		: CDEM.INF(CD Emulator の入力ファイル)の読み込み 
//--------------------------------------------------------------------------------------------------
#ifndef	__CDEINF_H__
#define	__CDEINF_H__

#include "common.h"
#include <string>
#include <vector>
#include <map>

#define	CDE_MAX_TRACKS		(98)

// [data.xxx] のファイル 1 行 
struct CDE_ITEM {
	s32			index;			// インデックス番号 
	s32			mode;			// -1=audio、0/1/2 
	s32			form;			// mode=2 のときの form（0=指定なし、1、2）
	s32			line;			// INF の行番号（メッセージ用）
	bool		hasLen;			// $len 指定あり 
	u32			len;			// $len（セクター数）
	std::string	path;			// INF に書かれたパス（ドライブ展開後、区切りは '\\'）
	std::string	fsPath;			// 実際に開くパス 
};

// トラック定義 
struct CDE_TRACKDEF {
	std::string				name;
	bool					audio;
	std::vector<CDE_ITEM>	items;
};

// INF 全体 
struct CDE_INF {
	std::string							name;		// メッセージ用の INF ファイル名（ディレクトリなし）
	std::map<std::string, std::string>	drives;		// 大文字ドライブ名 → パス 
	std::vector<std::string>			trackNames;	// [tracks] の並び（大文字）
	std::map<std::string, CDE_TRACKDEF>	defs;		// 大文字名 → 定義 
};

// INF を読む。失敗は false（理由は err）
bool CdeInfLoad(const char *path, CDE_INF *inf, std::string *err);

#endif	// __CDEINF_H__
