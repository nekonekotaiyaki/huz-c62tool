//--------------------------------------------------------------------------------------------------
// File		: cdelayout.h
// Desc		: トラック定義からセクター配置(CDEM.CDE のレコード列)を作る 
//--------------------------------------------------------------------------------------------------
#ifndef	__CDELAYOUT_H__
#define	__CDELAYOUT_H__

#include "common.h"
#include "cdeinf.h"
#include <string>
#include <vector>

// ギャップのセクター数 
// 値は NXCD98.TXT 4.5、BGTEST、実験 C01〜C26 の CDMAKE 出力で確認 
#define	CDE_GAP_AUDIO_TO_DATA_AUDIO		(75)	// オーディオ → データ: オーディオ側 
#define	CDE_GAP_AUDIO_TO_DATA_DATA		(150)	// オーディオ → データ: データ側 
#define	CDE_GAP_DATA_POST				(150)	// データ → オーディオ: データのポストギャップ 
#define	CDE_GAP_DATA_TO_AUDIO_VIRTUAL	(150)	// データ → オーディオ: オーディオの仮想プリギャップ 

// 区分（レコード +0C）
#define	CDE_KIND_VIRTUAL	(0)		// 仮想（データ→オーディオのオーディオ側のプリギャップ）
#define	CDE_KIND_FILE		(1)
#define	CDE_KIND_GAP		(4)

// 副区分（レコード +0E）
#define	CDE_SUB_DATA_FILE	(1)
#define	CDE_SUB_AUDIO_FILE	(2)		// 仮想区間もこの値 
#define	CDE_SUB_GAP			(3)		// トラック前のギャップ 
#define	CDE_SUB_POSTGAP		(4)		// データトラック後ろのポストギャップ 

// 種別（レコード +01）。MODE0/1/2 は 1/2/3 
#define	CDE_TYPE_AUDIO			(0)
#define	CDE_TYPE_MODE2_FORM1	(4)
#define	CDE_TYPE_MODE2_FORM2	(5)

// セクター配置 1 区間（CDE のレコード 1 つ）
struct CDE_RECORD {
	u8			type;			// CDE_TYPE_* 
	u8			tno;
	u8			index;
	u32			lba;
	u32			sectors;
	u16			kind;			// CDE_KIND_* 
	u16			sub;			// CDE_SUB_* 
	u16			dosTime;		// ファイルの更新時刻（DOS 形式）
	u16			dosDate;
	u32			fileSize;
	u32			control;		// 04=データ 
	std::string	path;			// ファイルは INF のパス（小文字）、ギャップは "gap"、仮想は "virtual"
};

// 配置を作る。ファイルを開いてサイズを調べる。失敗は false 
bool CdeLayout(const CDE_INF &inf, std::vector<CDE_RECORD> *rec, std::string *err);

#endif	// __CDELAYOUT_H__
