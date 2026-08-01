//--------------------------------------------------------------------------------------------------
// File		: cmd_common.cpp
// Desc		: コマンド処理共通 
//--------------------------------------------------------------------------------------------------
#include "cmd_common.h"
#include "bmpreader.h"

//--------------------------------------------------------------------------------------------------
// LoadBmp
// Desc		: ビットマップファイルを読み込む 
// Param	: ファイルパス 
//			: イメージ情報を受け取るポインタへのポインタ 
//			: CLUT情報を受け取るポインタへポインタ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 LoadBmp(const char *path, Image **image, Clut **clut)
{
	// bmpかどうか 
	{	
		// マジックナンバーでBMP判定
		FILE *fp = fopen(path, "rb");
		if (!fp) {
			fprintf(stderr, "cannot open: %s\n", path);
			return (-1);
		}

		u16 type;
		fread(&type, 2, 1, fp);
		fclose(fp);
		if (type != 0x4d42) {
			fprintf(stderr, "not a bmp file: %s\n", path);
			return (-1);
		}
	}

	// 読み込む 
	BitmapReader reader;
	if (reader.fromFile(path, image, clut) < 0) {
		if (*image) {
			delete *image;
			*image = nullptr;
		}
		if (*clut) {
			delete *clut;
			*clut  = nullptr;
		}
		return (-1);
	}
	return (0);
}

//--------------------------------------------------------------------------------------------------
// BuildOutputFiles
// Desc		: 出力ファイルリスト構築（拡張子除去、-oがなければ入力から生成） 
// Param	: 入力ファイルリスト 
//			: 出力ファイルリストを受け取るコンテナの参照 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void BuildOutputFiles(const std::vector<std::string> &inputs, std::vector<std::string> &outputs)
{
	// 数が合わないときは空扱い
	if (!outputs.empty() && (outputs.size() != inputs.size())) {
		outputs.clear();
	}
	if (outputs.empty()) {
		for (const auto &f : inputs) {
			size_t pos = f.rfind('.');
			outputs.push_back(pos != std::string::npos ? f.substr(0, pos) : f);
		}
	}
	else {
		for (auto &f : outputs) {
			size_t pos = f.rfind('.');
			if (pos != std::string::npos) {
				size_t sep = f.find_last_of("/\\");
				if ((sep == std::string::npos) || (pos > sep)) {
					f = f.substr(0, pos);
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------
// ExpandIndirectFile
// Desc		: インダイレクトファイル（@file）展開
// Param	: インダイレクトファイルパス 
//			: ファイルリストを受け取るコンテナの参照 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ExpandIndirectFile(const char *path, std::vector<std::string> &files)
{
	FILE *fp = fopen(path, "r");
	if (!fp) {
		fprintf(stderr, "cannot open indirect file: %s\n", path);
		return (-1);
	}

	char str[256];
	while (fgets(str, sizeof(str), fp)) {
		std::string f = str;
		if (!f.empty() && f.back() == '\n') {
			f.pop_back();
		}
		if (!f.empty() && f.back() == '\r') {
			f.pop_back();
		}
		if (!f.empty()) {
			files.push_back(f);
		}
	}
	fclose(fp);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// CollectInputFiles
// Desc		: argtable3のinfiles->svalから入力ファイルリストを構築する 
//			: "@file"形式の引数は自動的にExpandIndirectFileで展開する 
// Param	: argtable3のsval配列(const char**) 
//			: 要素数 
//			: 展開後の入力ファイルリストを受け取るコンテナの参照 
// Return	:  0=成功 
//			: -1=失敗(インダイレクトファイルが開けなかった等) 
//--------------------------------------------------------------------------------------------------
s32 CollectInputFiles(const char * const *rawFiles, s32 count, std::vector<std::string> &inputs)
{
	for (s32 i = 0; i < count; i++) {
		std::string arg = rawFiles[i];
		if (!arg.empty() && (arg[0] == '@')) {
			// '@'を除いたパスをインダイレクトファイルとして展開 
			if (ExpandIndirectFile(arg.c_str() + 1, inputs) < 0) {
				return (-1);
			}
		}
		else {
			inputs.push_back(arg);
		}
	}
	return (0);
}
