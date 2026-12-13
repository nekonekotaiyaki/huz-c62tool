//--------------------------------------------------------------------------------------------------
// File		: cdeinf.cpp
// Desc		: CDEM.INF(CD Emulator の入力ファイル)の読み込み 
//			: 書式は NXCD98.TXT による。
//			:   [drives]       A=path（複数文字のドライブ名も可）
//			:   [tracks]       トラック名を並べる 
//			:   [data.name]    mode=audio|0|1|2、form=、index=、[$hexlen] drive:file 
//			: 大文字小文字は区別しない。';' 以降はコメント 
//--------------------------------------------------------------------------------------------------
#include "cdeinf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fstream>

//--------------------------------------------------------------------------------------------------
// 文字列ユーティリティ 
//--------------------------------------------------------------------------------------------------
static std::string Trim(const std::string &s)
{
	size_t b = s.find_first_not_of(" \t\r\n");
	if (b == std::string::npos) {
		return (std::string());
	}
	size_t e = s.find_last_not_of(" \t\r\n");
	return (s.substr(b, e - b + 1));
}
static std::string Upper(std::string s)
{
	for (size_t i = 0; i < s.size(); i++) {
		s[i] = (char)toupper((unsigned char)s[i]);
	}
	return (s);
}
static std::string Lower(std::string s)
{
	for (size_t i = 0; i < s.size(); i++) {
		s[i] = (char)tolower((unsigned char)s[i]);
	}
	return (s);
}
static bool SplitKv(const std::string &line, std::string *k, std::string *v)
{
	size_t p = line.find('=');
	if (p == std::string::npos) {
		return (false);
	}
	*k = Lower(Trim(line.substr(0, p)));
	*v = Trim(line.substr(p + 1));
	return (true);
}
// '/' を '\\' にそろえる 
static std::string Back(std::string s)
{
	for (size_t i = 0; i < s.size(); i++) {
		if (s[i] == '/') {
			s[i] = '\\';
		}
	}
	return (s);
}
// '\\' を '/' にそろえる 
static std::string Fwd(std::string s)
{
	for (size_t i = 0; i < s.size(); i++) {
		if (s[i] == '\\') {
			s[i] = '/';
		}
	}
	return (s);
}
static bool IsAbs(const std::string &p)
{
	return (!p.empty() && ((p[0] == '/') || ((p.size() > 1) && (p[1] == ':'))));
}

//--------------------------------------------------------------------------------------------------
// CdeInfLoad
// Desc		: INF を読む 
// Param	: パス 
//			: 結果 
//			: エラー文字列 
// Return	: true=成功 
//--------------------------------------------------------------------------------------------------
bool CdeInfLoad(const char *path, CDE_INF *inf, std::string *err)
{
	std::ifstream f(path);
	if (!f) {
		*err = std::string("cannot open ") + path;
		return (false);
	}

	// 相対パスは INF のあるディレクトリが基準 
	std::string base = Fwd(path);
	size_t sl = base.rfind('/');
	inf->name = (sl == std::string::npos) ? base : base.substr(sl + 1);
	base = (sl == std::string::npos) ? std::string() : base.substr(0, sl + 1);

	enum { SEC_NONE, SEC_DRIVES, SEC_TRACKS, SEC_DATA } sec = SEC_NONE;
	CDE_TRACKDEF *cur = nullptr;
	s32 curMode = -2;			// -2=未指定 
	s32 curForm = 0;
	s32 dataSections = 0;
	s32 curIndex = 1;			// 省略時は 1 
	s32 lastIndex = -1;
	std::string line;
	s32 lineNo = 0;
	char where[256];

	while (std::getline(f, line)) {
		lineNo++;
		snprintf(where, sizeof(where), "Error %s  %d: ", inf->name.c_str(), lineNo);

		// DOS のテキストは Ctrl-Z(1Ah) で終わることがある 
		size_t z = line.find('\x1a');
		if (z != std::string::npos) {
			line.erase(z);
			if (line.find_first_not_of(" \t\r") == std::string::npos) {
				break;
			}
		}
		size_t c = line.find(';');
		if (c != std::string::npos) {
			line.erase(c);
		}
		line = Trim(line);
		if (line.empty()) {
			continue;
		}

		if (line[0] == '[') {
			size_t e = line.find(']');
			if (e == std::string::npos) {
				*err = std::string(where) + "missing ]";
				return (false);
			}
			std::string name = Lower(Trim(line.substr(1, e - 1)));
			if (name == "drives") {
				sec = SEC_DRIVES;
			}
			else if (name == "tracks") {
				sec = SEC_TRACKS;
			}
			else if (name.compare(0, 5, "data.") == 0) {
				sec = SEC_DATA;
				dataSections++;
				std::string tn = Upper(name.substr(5));
				if (inf->defs.count(tn)) {
					*err = std::string(where) + "duplicate track " + tn;
					return (false);
				}
				CDE_TRACKDEF &d = inf->defs[tn];
				d.name = tn;
				d.audio = false;
				cur = &d;
				curMode = -2;
				curForm = 0;
				curIndex = 1;
				lastIndex = -1;
			}
			else {
				*err = std::string(where) + "unknown section " + name;
				return (false);
			}
			continue;
		}

		if (sec == SEC_DRIVES) {
			std::string k, v;
			if (!SplitKv(line, &k, &v) || k.empty()) {
				*err = std::string(where) + "bad drive definition";
				return (false);
			}
			inf->drives[Upper(k)] = v;
		}
		else if (sec == SEC_TRACKS) {
			inf->trackNames.push_back(Upper(line));
		}
		else if (sec == SEC_DATA) {
			std::string k, v;
			bool kv = SplitKv(line, &k, &v);
			if (kv && (k == "mode")) {
				std::string m = Lower(v);
				s32 mode;
				if (m == "audio") {
					mode = -1;
				}
				else if ((m == "0") || (m == "1") || (m == "2")) {
					mode = m[0] - '0';
				}
				else {
					*err = std::string(where) + "bad mode " + v;
					return (false);
				}
				if (cur->audio && (mode != -1)) {
					*err = std::string(where) + "mode after audio";
					return (false);
				}
				if ((mode == -1) && !cur->items.empty()) {
					*err = std::string(where) + "audio after data mode";
					return (false);
				}
				if (mode == -1) {
					cur->audio = true;
				}
				curMode = mode;
			}
			else if (kv && (k == "form")) {
				// form=1/2 は mode=2 のファイルの種別になる（CDE のレコード +01 が 4/5）
				if ((v != "1") && (v != "2")) {
					*err = std::string(where) + "bad form " + v;
					return (false);
				}
				curForm = v[0] - '0';
			}
			else if (kv && (k == "index")) {
				s32 n = atoi(v.c_str());
				if ((n < 0) || (n > 99)) {
					*err = std::string(where) + "bad index";
					return (false);
				}
				if (n <= lastIndex) {
					*err = std::string(where) + "index must increase";
					return (false);
				}
				curIndex = n;
			}
			else {
				// ファイル行: [$hex] DRIVE:path 
				CDE_ITEM it;
				it.hasLen = false;
				it.len = 0;
				std::string rest = line;
				if (rest[0] == '$') {
					size_t sp = 1;
					while ((sp < rest.size()) && isxdigit((unsigned char)rest[sp])) {
						sp++;
					}
					it.len = (u32)strtoul(rest.substr(1, sp - 1).c_str(), nullptr, 16);
					it.hasLen = true;
					rest = Trim(rest.substr(sp));
				}
				size_t colon = rest.find(':');
				if ((colon == std::string::npos) || (colon == 0)) {
					*err = std::string(where) + "bad file line";
					return (false);
				}
				std::string drv = Upper(Trim(rest.substr(0, colon)));
				std::map<std::string, std::string>::iterator d = inf->drives.find(drv);
				if (d == inf->drives.end()) {
					*err = std::string(where) + "unknown drive " + drv;
					return (false);
				}
				// CDE に書くパス: ドライブのパス + '\\' + ファイル名 
				std::string dir = Back(d->second);
				std::string rel = Back(Trim(rest.substr(colon + 1)));
				if (!dir.empty() && (dir[dir.size() - 1] != '\\')) {
					dir += '\\';
				}
				while (!rel.empty() && (rel[0] == '\\')) {
					rel.erase(0, 1);
				}
				// CDMAKE は CDE に書くパスを小文字にする（BGTEST、実験 C01〜C26 で確認）
				it.path = Lower(dir + rel);
				it.fsPath = Fwd(dir + rel);
				if (!IsAbs(it.fsPath)) {
					it.fsPath = base + it.fsPath;
				}
				it.index = curIndex;
				it.mode = curMode;
				it.form = curForm;
				// CAUTION: CDMAKE の表示する行番号は、実際の行より「それまでの [data.xxx] の数」だけ大きい
				//			（実験 C14、C26 から。理由は不明）
				it.line = lineNo + dataSections;
				if (curMode == -2) {
					*err = std::string(where) + "mode is not defined";
					return (false);
				}
				lastIndex = curIndex;
				cur->items.push_back(it);
			}
		}
		else {
			*err = std::string(where) + "line outside of section";
			return (false);
		}
	}

	if (inf->trackNames.empty()) {
		*err = "no tracks";
		return (false);
	}
	if (inf->trackNames.size() > CDE_MAX_TRACKS) {
		*err = "too many tracks (max 98)";
		return (false);
	}
	return (true);
}
