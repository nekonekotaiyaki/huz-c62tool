//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: cdmake - CDEM.INF から CD Emulator 用のセクター配置ファイル(CDEM.CDE)を作る 
//--------------------------------------------------------------------------------------------------
#include "common.h"
#include "cdeinf.h"
#include "cdelayout.h"
#include "cderegist.h"
#include "cdewriter.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <string>
#include <vector>

extern "C" {
#include "argtable3/argtable3.h"
}

#define APP_NAME	("cdmake")
#define APP_VERSION	("0.01")

//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ 
// Param	: おまじない 
// Return	: おまじない 
//--------------------------------------------------------------------------------------------------
int main(int argc, char *argv[])
{
	struct arg_str *outfile = arg_str0("o", NULL, "<file>", "output CDE file (default: CDEM.CDE next to the input)");
	struct arg_str *stampArg = arg_str0(NULL, "stamp", "<YYYY-MM-DD HH:MM:SS>", "build time to write (default: now)");
	struct arg_file *tocfile = arg_file0(NULL, "toc", "<CDEM.CDE>", "print the layout of a CDE file (like EMTOC) and exit");
	struct arg_file *regfile = arg_file0(NULL, "regist", "<REGIST.BIN>", "write the registration block and exit");
	struct arg_lit *list = arg_lit0("l", "list", "print the layout after building (same format as EMTOC)");
	struct arg_lit *msf = arg_lit0("m", "msf", "print the layout in MSF (with --list)");
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_file *infile = arg_file0(NULL, NULL, "<CDEM.INF>", "input INF file");
	struct arg_end *end = arg_end(10);
	void *argtable[] = { outfile, stampArg, tocfile, regfile, list, msf, help, infile, end };

	s32 nerrors = arg_parse(argc, argv, argtable);
	if (help->count > 0) {
		printf("%s %s\n\n", APP_NAME, APP_VERSION);
		printf("Usage: cdmake");
		arg_print_syntax(stdout, argtable, "\n");
		arg_print_glossary(stdout, argtable, "  %-25s %s\n");
		printf("\n");
		printf("  CD Emulator (NXCD98) compatible CDE builder, restored from the available documents.\n");
		printf("  Supports MODE1 and audio tracks only. Unconfirmed parts are marked CAUTION in the source.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (0);
	}
	if (nerrors > 0) {
		arg_print_errors(stderr, end, APP_NAME);
		fprintf(stderr, "Try 'cdmake --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}

	// --toc: CDE を読んで表示するだけ 
	if (tocfile->count > 0) {
		FILE *tf = fopen(tocfile->filename[0], "rb");
		if (!tf) {
			fprintf(stderr, "cannot open %s\n", tocfile->filename[0]);
			arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
			return (-1);
		}
		std::vector<u8> bin;
		u8 tmp[4096];
		size_t got;
		while ((got = fread(tmp, 1, sizeof(tmp), tf)) > 0) {
			bin.insert(bin.end(), tmp, tmp + got);
		}
		fclose(tf);
		std::vector<CDE_RECORD> rec;
		std::string err, warn;
		bool doMsf = (msf->count > 0);
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		if (!CdeParse(bin, &rec, &err, &warn)) {
			fprintf(stderr, "%s\n", err.c_str());
			return (-1);
		}
		CdePrint(rec, doMsf);
		if (!warn.empty()) {
			fprintf(stderr, "Warning: %s\n", warn.c_str());
		}
		return (0);
	}

	// --regist: 登録ブロックを書くだけ 
	if (regfile->count > 0) {
		std::vector<u8> bin;
		CdeRegistBuild(&bin);
		FILE *rf = fopen(regfile->filename[0], "wb");
		bool ok = (rf != NULL) && (fwrite(&bin[0], bin.size(), 1, rf) == 1);
		if (rf && (fclose(rf) != 0)) {
			ok = false;
		}
		if (!ok) {
			fprintf(stderr, "cannot write %s\n", regfile->filename[0]);
		}
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (ok ? 0 : -1);
	}
	if (infile->count == 0) {
		fprintf(stderr, "no input file. Try 'cdmake --help' for more information.\n");
		arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
		return (-1);
	}
	std::string in = infile->filename[0];
	std::string out;
	if (outfile->count > 0) {
		out = outfile->sval[0];
	}
	else {
		size_t p = in.find_last_of("/\\");
		out = ((p == std::string::npos) ? std::string() : in.substr(0, p + 1)) + "CDEM.CDE";
	}

	// ビルド時刻 
	CDE_STAMP stamp;
	if (stampArg->count > 0) {
		u32 v[6];
		if (sscanf(stampArg->sval[0], "%u-%u-%u %u:%u:%u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) {
			fprintf(stderr, "bad --stamp\n");
			arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));
			return (-1);
		}
		stamp.year = v[0]; stamp.month = v[1]; stamp.day = v[2];
		stamp.hour = v[3]; stamp.minute = v[4]; stamp.second = v[5];
	}
	else {
		time_t t = time(NULL);
		struct tm *lt = localtime(&t);
		stamp.year = (u32)(lt->tm_year + 1900); stamp.month = (u32)(lt->tm_mon + 1); stamp.day = (u32)lt->tm_mday;
		stamp.hour = (u32)lt->tm_hour; stamp.minute = (u32)lt->tm_min; stamp.second = (u32)lt->tm_sec;
	}
	bool doList = (list->count > 0);
	bool doMsf = (msf->count > 0);
	arg_freetable(argtable, sizeof(argtable)/sizeof(argtable[0]));

	// CDMAKE と同じ表示（先頭に INF 名、最後に入出力ファイル名）
	{
		size_t p = in.find_last_of("/\\");
		printf("%s\n", (p == std::string::npos) ? in.c_str() : in.c_str() + p + 1);
	}
	CDE_INF inf;
	std::string err;
	if (!CdeInfLoad(in.c_str(), &inf, &err)) {
		printf("%s\n", err.c_str());
		return (-1);
	}
	std::vector<CDE_RECORD> rec;
	if (!CdeLayout(inf, &rec, &err)) {
		printf("%s\n", err.c_str());
		return (-1);
	}

	std::vector<u8> bin;
	CdeBuild(rec, stamp, &bin);
	FILE *fp = fopen(out.c_str(), "wb");
	if ((fp == NULL) || (fwrite(&bin[0], bin.size(), 1, fp) != 1)) {
		fprintf(stderr, "cannot write %s\n", out.c_str());
		if (fp) {
			fclose(fp);
		}
		return (-1);
	}
	fclose(fp);
	{
		size_t p = in.find_last_of("/\\");
		size_t q = out.find_last_of("/\\");
		printf("\n   information file (INF):%s\n", (p == std::string::npos) ? in.c_str() : in.c_str() + p + 1);
		printf("      generate file (CDE):%s\n", (q == std::string::npos) ? out.c_str() : out.c_str() + q + 1);
	}
	if (doList) {
		printf("\n");
		CdePrint(rec, doMsf);
	}
	return (0);
}
