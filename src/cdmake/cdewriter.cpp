//--------------------------------------------------------------------------------------------------
// File		: cdewriter.cpp
// Desc		: CDEM.CDE の書き出し 
//			: 形式は BGTEST のサンプルから読み取ったもの（資料には書かれていない）。リトルエンディアン。
//			:   +0000  テキストヘッダ（Ctrl-Z で終わり、0x9F まで 0 で埋める）
//			:   +00A0  u16 3（固定）、u16 レコード数、u16 時刻、u16 日付（ビルド時刻）、
//			:          01 00 00 01 96 00 00 00（固定）、+00B0 u8 使ったモードのビット、
//			:          +00FE チェック値（u8 と、その符号反転 u8）
//			:   +0100〜 256 バイトずつのレコード、FFFFFFFF で始まる終端レコード、末尾に FF + 0 × 15 
//			: レコード:
//			:   +00 u8 0、+01 u8 種別、+02 TNO、+03 INDEX、+04 u32 LBA、+08 u32 セクター数 
//			:   +0C u16 区分、+0E u16 副区分、+10 u16 時刻、+12 u16 日付、+14 u32 ファイルサイズ 
//			:   +18 u32 コントロール、+80 パス（NUL 終端、'\\' 区切り。ギャップは "gap"）
//--------------------------------------------------------------------------------------------------
#include "cdewriter.h"
#include <stdio.h>
#include <string.h>

#define	CDE_HEADER_SIZE		(0x100)
#define	CDE_RECORD_SIZE		(0x100)
#define	CDE_PATH_OFFSET		(0x80)
#define	CDE_PATH_MAX		(CDE_RECORD_SIZE - CDE_PATH_OFFSET - 1)

// ヘッダの固定テキスト。"control file" までは、読む側が形式の判定に使う。"version 3.00" のあとは、作ったツールの名前（長さは変えない）
// "\r" の次の 0xAB はサンプルのまま 
static const char HEADER_TEXT_1[] = "CD Emulator control file version 3.00 created by huz-c62 cdmake \r\xab" "uild ";

// static functions
static void Put16(u8 *p, u32 v);
static void Put32(u8 *p, u32 v);

static void Put16(u8 *p, u32 v)
{
	p[0] = (u8)(v);
	p[1] = (u8)(v >> 8);
}
static void Put32(u8 *p, u32 v)
{
	p[0] = (u8)(v);
	p[1] = (u8)(v >> 8);
	p[2] = (u8)(v >> 16);
	p[3] = (u8)(v >> 24);
}
//--------------------------------------------------------------------------------------------------
// CdeBuild
// Desc		: CDE のバイト列を作る 
// Param	: レコード列 
//			: ビルド時刻 
//			: 出力 
// Return	: なし 
// 規則（実験 C01〜C26 で確認）:
//			  +A2 は同じファイルの重複を 1 つとして数えたレコード数（C25）。
//			  +B0 のビット: 0=オーディオ、1=MODE0、2=MODE1、3=MODE2、4=FORM1、5=FORM2 
//			  +FE = -(ヘッダ 0x00〜0xFD の合計 + 終端レコードまでの全レコードの合計)、+FF = -(+FE)
// CAUTION	: +A8〜+AF（01 00 00 01 96 00 00 00）は固定値で、意味は不明 
//--------------------------------------------------------------------------------------------------
void CdeBuild(const std::vector<CDE_RECORD> &rec, const CDE_STAMP &stamp, std::vector<u8> *out)
{
	size_t n = rec.size();
	out->assign(CDE_HEADER_SIZE + (n + 1) * CDE_RECORD_SIZE + 0x10, 0);
	u8 *d = &(*out)[0];

	// ヘッダのテキスト 
	char text[128];
	size_t l1 = strlen(HEADER_TEXT_1);
	memcpy(text, HEADER_TEXT_1, l1);
	int l2 = snprintf(text + l1, sizeof(text) - l1, "%04u-%02u-%02u %02u:%02u:%02u\r\n\x1a",
		stamp.year, stamp.month, stamp.day, stamp.hour, stamp.minute, stamp.second);
	memcpy(d, text, l1 + (size_t)l2);

	// +A0 
	u32 maxTno = 0;
	for (size_t i = 0; i < n; i++) {
		if (rec[i].tno > maxTno) {
			maxTno = rec[i].tno;
		}
	}
	(void)maxTno;
	Put16(d + 0xa0, 3);
	u32 count = 0;
	u32 bits = 0;
	for (size_t i = 0; i < n; i++) {
		bool dup = false;
		if (rec[i].kind == CDE_KIND_FILE) {
			for (size_t j = 0; j < i; j++) {
				if ((rec[j].kind == CDE_KIND_FILE) && (rec[j].path == rec[i].path)) {
					dup = true;
					break;
				}
				}
			// 使ったモード（ギャップ、仮想は数えない）
			u8 t = rec[i].type;
			bits |= (t == CDE_TYPE_AUDIO) ? 0x01 : (t >= CDE_TYPE_MODE2_FORM1) ? (0x08 | (0x10 << (t - CDE_TYPE_MODE2_FORM1))) : (0x01 << t);
		}
		if (!dup) {
			count++;
		}
	}
	Put16(d + 0xa2, count);
	Put16(d + 0xa4, (stamp.hour << 11) | (stamp.minute << 5) | (stamp.second / 2));
	Put16(d + 0xa6, ((stamp.year - 1980) << 9) | (stamp.month << 5) | stamp.day);
	static const u8 fixedA8[8] = { 0x01, 0x00, 0x00, 0x01, 0x96, 0x00, 0x00, 0x00 };
	memcpy(d + 0xa8, fixedA8, sizeof(fixedA8));
	d[0xb0] = (u8)bits;

	// レコード 
	for (size_t i = 0; i < n; i++) {
		const CDE_RECORD &r = rec[i];
		u8 *p = d + CDE_HEADER_SIZE + i * CDE_RECORD_SIZE;
		p[0] = 0;
		p[1] = r.type;
		p[2] = r.tno;
		p[3] = r.index;
		Put32(p + 4, r.lba);
		Put32(p + 8, r.sectors);
		Put16(p + 0xc, r.kind);
		Put16(p + 0xe, r.sub);
		Put16(p + 0x10, r.dosTime);
		Put16(p + 0x12, r.dosDate);
		Put32(p + 0x14, r.fileSize);
		Put32(p + 0x18, r.control);
		size_t len = r.path.size();
		if (len > CDE_PATH_MAX) {
			len = CDE_PATH_MAX;
		}
		memcpy(p + CDE_PATH_OFFSET, r.path.c_str(), len);
	}

	// 終端 
	u8 *e = d + CDE_HEADER_SIZE + n * CDE_RECORD_SIZE;
	memset(e, 0, CDE_RECORD_SIZE);
	e[0] = e[1] = e[2] = e[3] = 0xff;
	d[CDE_HEADER_SIZE + (n + 1) * CDE_RECORD_SIZE] = 0xff;

	// チェック値 
	u32 sum = 0;
	for (size_t i = 0; i < 0xfe; i++) {
		sum += d[i];
	}
	for (size_t i = CDE_HEADER_SIZE; i < CDE_HEADER_SIZE + n * CDE_RECORD_SIZE; i++) {
		sum += d[i];
	}
	d[0xfe] = (u8)(0 - sum);
	d[0xff] = (u8)(sum);
}
//--------------------------------------------------------------------------------------------------
// CdeParse
// Desc		: CDE のバイト列を読んでレコード列にする。レコードは終端（FFFFFFFF）まで読む 
//			: （+A2 は重複を 1 つに数えた数で、実際のレコード数とは限らない）
// Param	: CDE のバイト列 
//			: レコード列 
//			: エラー 
//			: 警告（チェック値の不一致）
// Return	: true=成功 
//--------------------------------------------------------------------------------------------------
bool CdeParse(const std::vector<u8> &bin, std::vector<CDE_RECORD> *rec, std::string *err, std::string *warn)
{
	static const char magic[] = "CD Emulator control file";
	if ((bin.size() < CDE_HEADER_SIZE + CDE_RECORD_SIZE) || (memcmp(&bin[0], magic, sizeof(magic) - 1) != 0)) {
		*err = "not a CD Emulator control file";
		return (false);
	}
	const u8 *d = &bin[0];
	size_t n = 0;
	for (;; n++) {
		size_t o = CDE_HEADER_SIZE + n * CDE_RECORD_SIZE;
		if (o + CDE_RECORD_SIZE > bin.size()) {
			*err = "CDE file is truncated (no end record)";
			return (false);
		}
		if ((d[o] == 0xff) && (d[o + 1] == 0xff) && (d[o + 2] == 0xff) && (d[o + 3] == 0xff)) {
			break;
		}
		const u8 *p = d + o;
		CDE_RECORD r;
		r.type = p[1];
		r.tno = p[2];
		r.index = p[3];
		r.lba = p[4] | (p[5] << 8) | (p[6] << 16) | ((u32)p[7] << 24);
		r.sectors = p[8] | (p[9] << 8) | (p[10] << 16) | ((u32)p[11] << 24);
		r.kind = (u16)(p[0xc] | (p[0xd] << 8));
		r.sub = (u16)(p[0xe] | (p[0xf] << 8));
		r.dosTime = (u16)(p[0x10] | (p[0x11] << 8));
		r.dosDate = (u16)(p[0x12] | (p[0x13] << 8));
		r.fileSize = p[0x14] | (p[0x15] << 8) | (p[0x16] << 16) | ((u32)p[0x17] << 24);
		r.control = p[0x18] | (p[0x19] << 8) | (p[0x1a] << 16) | ((u32)p[0x1b] << 24);
		size_t len = 0;
		while ((len < CDE_PATH_MAX) && p[CDE_PATH_OFFSET + len]) {
			len++;
		}
		r.path.assign((const char *)p + CDE_PATH_OFFSET, len);
		rec->push_back(r);
	}

	// チェック値 
	u32 sum = 0;
	for (size_t i = 0; i < 0xfe; i++) {
		sum += d[i];
	}
	for (size_t i = CDE_HEADER_SIZE; i < CDE_HEADER_SIZE + n * CDE_RECORD_SIZE; i++) {
		sum += d[i];
	}
	if ((d[0xfe] != (u8)(0 - sum)) || (d[0xff] != (u8)sum)) {
		*warn = "check value mismatch";
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// CdePrint
// Desc		: 一覧を表示する（EMTOC の表示と同じ書式。先頭のツール名の行だけは違う）
//			: 先頭の記号: '#'=トラックの TOC 開始（INDEX 1 以降の最初）、'>'=INDEX 0 で始まるトラックの先頭 
// Param	: レコード列 
//			: true=MSF 表示（絶対時間 = LBA + 150）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CdePrint(const std::vector<CDE_RECORD> &rec, bool msf)
{
	printf("CDE file list\n");
	printf("FILE NAME:CDEM.CDE\n\n");
	static const char bar[] = "-------------------------------------------------------------------------------\n";
	printf("%s", bar);

	u32 end = 0;
	for (size_t i = 0; i < rec.size(); i++) {
		const CDE_RECORD &r = rec[i];
		if ((i > 0) && (rec[i - 1].tno != r.tno)) {
			printf("%s", bar);
		}
		bool firstOfTrack = (i == 0) || (rec[i - 1].tno != r.tno);
		bool started = false;			// このトラックで INDEX 1 以降が既に出たか 
		for (size_t j = i; j > 0 && rec[j - 1].tno == r.tno; j--) {
			if (rec[j - 1].index >= 1) {
				started = true;
			}
		}
		char head = ' ';
		if ((r.index >= 1) && !started) {
			head = '#';
		}
		else if (firstOfTrack && (r.index == 0)) {
			head = '>';
		}

		char a[32];
		char l[32];
		if (msf) {
			u32 s = r.lba + 150;
			snprintf(a, sizeof(a), "%02u'%02u\"%02u", s / 4500, (s / 75) % 60, s % 75);
			snprintf(l, sizeof(l), "%02u'%02u\"%02u", r.sectors / 4500, (r.sectors / 75) % 60, r.sectors % 75);
		}
		else {
			snprintf(a, sizeof(a), "%08X", r.lba);
			snprintf(l, sizeof(l), "%08X", r.sectors);
		}
		const char *label = "";
		switch (r.type) {
		case CDE_TYPE_AUDIO:	label = "[CD-DA ] ";	break;
		case 1:					label = "[MODE 0] ";	break;
		case 2:					label = "[MODE 1] ";	break;
		case 3:					label = "[MODE 2] ";	break;
		default:				break;
		}
		char kind = (r.kind == CDE_KIND_FILE) ? 'D' : (r.kind == CDE_KIND_VIRTUAL) ? 'V' : 'G';
		printf("%c %s  %s  0 TNO:%u X:%u %02X %s%c %s\n", head, a, l, r.tno, r.index, r.control, label, kind, r.path.c_str());
		end = r.lba + r.sectors;
	}
	printf("%s", bar);
	if (msf) {
		u32 s = end + 150;
		printf("> %02u'%02u\"%02u  99'59\"74 Lead out \n", s / 4500, (s / 75) % 60, s % 75);
	}
	else {
		printf("> %08X  FFFFFFFF Lead out \n", end);
	}
}
