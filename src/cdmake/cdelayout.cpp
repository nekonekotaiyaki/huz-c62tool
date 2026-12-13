//--------------------------------------------------------------------------------------------------
// File		: cdelayout.cpp
// Desc		: トラック定義からセクター配置(CDEM.CDE のレコード列)を作る 
//--------------------------------------------------------------------------------------------------
#include "cdelayout.h"
#include <sys/stat.h>
#include <time.h>
#include <string.h>
#include <stdio.h>

#define	AUDIO_SECTOR	(2352)
#define	MODE1_SECTOR	(2048)

#define	WARNING_TRACK_SECTORS	(4 * 75)		// これより短いトラックは警告 

// static functions
static u8 TypeOf(bool audio, s32 mode, s32 form);
static u32 UnitOf(u8 type);
static bool GetFileInfo(const std::string &path, u64 *size, u16 *dosTime, u16 *dosDate);
static void AddGap(std::vector<CDE_RECORD> *rec, u32 *lba, u32 sectors, u8 tno, u8 index, u8 type, u16 sub);

//--------------------------------------------------------------------------------------------------
// TypeOf
// Desc		: レコード +01 の種別。0=CD-DA、1/2/3=MODE0/1/2、4/5=MODE2 FORM1/FORM2 
//			: （実験 C16〜C19 で確認。セクターは mode によらず 2048 バイト単位）
// Param	: オーディオか 
//			: モード 
//			: form（0=指定なし）
// Return	: 種別 
//--------------------------------------------------------------------------------------------------
static u8 TypeOf(bool audio, s32 mode, s32 form)
{
	if (audio) {
		return (CDE_TYPE_AUDIO);
	}
	if ((mode == 2) && (form == 1)) {
		return (CDE_TYPE_MODE2_FORM1);
	}
	if ((mode == 2) && (form == 2)) {
		return (CDE_TYPE_MODE2_FORM2);
	}
	return ((u8)(mode + 1));
}
//--------------------------------------------------------------------------------------------------
// UnitOf
// Desc		: 種別ごとの 1 セクターあたりのファイルのバイト数 
// Param	: 種別 
// Return	: バイト数 
// CAUTION	: MODE2 が 2336 であることは実験 C20 で確認（4106 バイトが 2 セクター）。
//			  MODE0、FORM1、FORM2 は、実験のファイルでは MODE1 との区別がつかず、推定の値 
//--------------------------------------------------------------------------------------------------
static u32 UnitOf(u8 type)
{
	switch (type) {
	case CDE_TYPE_AUDIO:		return (AUDIO_SECTOR);
	case 1:						return (2336);					// MODE0（推定）
	case 2:						return (MODE1_SECTOR);
	case 3:						return (2336);					// MODE2 
	case CDE_TYPE_MODE2_FORM1:	return (2048);					// 推定 
	default:					return (2324);					// FORM2（推定）
	}
}
//--------------------------------------------------------------------------------------------------
// GetFileInfo
// Desc		: ファイルサイズと更新時刻(DOS 形式、ローカル時刻)を得る 
// Param	: パス 
//			: サイズ 
//			: 時刻 
//			: 日付 
// Return	: true=成功 
//--------------------------------------------------------------------------------------------------
static bool GetFileInfo(const std::string &path, u64 *size, u16 *dosTime, u16 *dosDate)
{
	struct stat st;
	if (stat(path.c_str(), &st) != 0) {
		return (false);
	}
	*size = (u64)st.st_size;
	time_t t = st.st_mtime;
	struct tm *lt = localtime(&t);
	if (lt && (lt->tm_year >= 80)) {
		*dosTime = (u16)((lt->tm_hour << 11) | (lt->tm_min << 5) | (lt->tm_sec / 2));
		*dosDate = (u16)(((lt->tm_year - 80) << 9) | ((lt->tm_mon + 1) << 5) | lt->tm_mday);
	}
	else {
		*dosTime = 0;
		*dosDate = 0;
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// AddGap
// Desc		: ギャップ(path="gap")のレコードを追加する。type=0 でオーディオ。仮想区間は呼び出し側で直す 
// Param	: レコード列 
//			: 現在の LBA（進める）
//			: セクター数 
//			: TNO 
//			: インデックス 
//			: 種別 
//			: 副区分 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void AddGap(std::vector<CDE_RECORD> *rec, u32 *lba, u32 sectors, u8 tno, u8 index, u8 type, u16 sub)
{
	CDE_RECORD r;
	r.type = type;
	r.tno = tno;
	r.index = index;
	r.lba = *lba;
	r.sectors = sectors;
	r.kind = CDE_KIND_GAP;
	r.sub = sub;
	r.dosTime = 0;
	r.dosDate = 0;
	r.fileSize = 0;
	r.control = (type == CDE_TYPE_AUDIO) ? 0 : 4;
	r.path = "gap";
	rec->push_back(r);
	*lba += sectors;
}
//--------------------------------------------------------------------------------------------------
// CdeLayout
// Desc		: 配置を作る 
// Param	: INF 
//			: 結果 
//			: エラー文字列 
// Return	: true=成功 
// 規則（実験 C01〜C26 の CDMAKE 出力で確認）:
//			  最初のトラックは LBA 0（00:02:00）から始め、プリギャップは入れない。
//			  オーディオ→データ: オーディオのギャップ 75 + データのギャップ 150（どちらも TNO は次のトラック、INDEX 0）。
//			  データ→オーディオ: 前のデータトラックの最後の INDEX で、データのポストギャップ 150、
//			    次のオーディオトラックの先頭に仮想区間 150（INDEX 0）。
//			  データ→データ、オーディオ→オーディオ、最後のトラックの後ろには入れない。
//			  INDEX 0 のファイルは、そのまま INDEX 0 の区間として並ぶ。
//			  $len は不足分を 0 で埋め、超過分は捨てる（超過のとき警告）。
// CAUTION	: トラックが 4 秒未満の警告を、ファイルのセクター数の合計（ギャップを含まない）で判定している 
//--------------------------------------------------------------------------------------------------
bool CdeLayout(const CDE_INF &inf, std::vector<CDE_RECORD> *rec, std::string *err)
{
	u32 lba = 0;

	for (size_t t = 0; t < inf.trackNames.size(); t++) {
		std::map<std::string, CDE_TRACKDEF>::const_iterator di = inf.defs.find(inf.trackNames[t]);
		if (di == inf.defs.end()) {
			*err = "track " + inf.trackNames[t] + " is not defined";
			return (false);
		}
		const CDE_TRACKDEF &def = di->second;
		if (def.items.empty()) {
			*err = "track " + def.name + " has no data";
			return (false);
		}
		bool audio = def.audio;
		u8 tno = (u8)(t + 1);
		bool prevKnown = (t > 0);
		bool prevAudio = false;
		if (prevKnown) {
			prevAudio = inf.defs.find(inf.trackNames[t - 1])->second.audio;
		}
		u8 firstType = TypeOf(audio, def.items[0].mode, 0);

		// 前のトラックとの境目 
		if (prevKnown && prevAudio && !audio) {
			AddGap(rec, &lba, CDE_GAP_AUDIO_TO_DATA_AUDIO, tno, 0, CDE_TYPE_AUDIO, CDE_SUB_GAP);
			AddGap(rec, &lba, CDE_GAP_AUDIO_TO_DATA_DATA, tno, 0, firstType, CDE_SUB_GAP);
		}
		else if (prevKnown && !prevAudio && audio) {
			// 仮想区間: 区分 0、副区分 2、パス "virtual" 
			AddGap(rec, &lba, CDE_GAP_DATA_TO_AUDIO_VIRTUAL, tno, 0, CDE_TYPE_AUDIO, CDE_SUB_AUDIO_FILE);
			rec->back().kind = CDE_KIND_VIRTUAL;
			rec->back().path = "virtual";
		}

		bool started = false;
		u8 lastIndex = 1;
		u8 lastType = firstType;
		u32 trackSectors = 0;
		for (size_t k = 0; k < def.items.size(); k++) {
			const CDE_ITEM &it = def.items[k];
			char where[128];
			snprintf(where, sizeof(where), "%s  %d: ", inf.name.c_str(), it.line);

			CDE_RECORD r;
			u64 size;
			if (!GetFileInfo(it.fsPath, &size, &r.dosTime, &r.dosDate)) {
				*err = std::string("Error ") + where + "File not found (" + it.path + ")";
				return (false);
			}
			r.type = TypeOf(audio, it.mode, it.form);
			u32 unit = UnitOf(r.type);
			u32 fileSectors = (u32)((size + unit - 1) / unit);
			if (it.hasLen && (it.len < fileSectors)) {
				printf("Warning %sFile size over than sector size (%s)\n", where, it.path.c_str());
			}
			r.tno = tno;
			r.index = (u8)it.index;
			r.lba = lba;
			r.sectors = it.hasLen ? it.len : fileSectors;
			if (r.sectors == 0) {
				// 実験 C22: CDE はできず、"Fatal Track no 2: Track size less than 4 seconds" と出る 
				snprintf(where, sizeof(where), "Fatal Track no %u: Track size less than 4 seconds", (u32)tno);
				*err = where;
				return (false);
			}
			r.kind = CDE_KIND_FILE;
			r.sub = audio ? CDE_SUB_AUDIO_FILE : CDE_SUB_DATA_FILE;
			r.fileSize = (u32)size;
			r.control = audio ? 0 : 4;
			r.path = it.path;
			rec->push_back(r);
			lba += r.sectors;
			trackSectors += r.sectors;
			if (it.index >= 1) {
				started = true;
			}
			lastIndex = (u8)it.index;
			lastType = TypeOf(audio, it.mode, 0);
		}
		if (!started) {
			*err = "track " + def.name + " has no index 1 or later";
			return (false);
		}
		if (trackSectors < WARNING_TRACK_SECTORS) {
			printf("Warning Track no %u: Track size less than 4 seconds\n", (u32)tno);
		}

		// データトラックの後ろ（次がオーディオのとき）にポストギャップ 
		if (!audio) {
			bool nextAudio = (t + 1 < inf.trackNames.size()) && inf.defs.find(inf.trackNames[t + 1])->second.audio;
			if (nextAudio) {
				AddGap(rec, &lba, CDE_GAP_DATA_POST, tno, lastIndex, lastType, CDE_SUB_POSTGAP);
			}
		}
	}
	return (true);
}
