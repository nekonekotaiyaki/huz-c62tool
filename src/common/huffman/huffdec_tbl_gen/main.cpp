//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: デコード用ハフマンテーブル生成 
//--------------------------------------------------------------------------------------------------
#include "common.h"
#include "huffman.h"
#include <stdio.h>
#include <stdarg.h>
#include <string>
#include <vector>

// エンコード用テーブル 
extern Huffman::ENTRY huffenc_dcy[12];
extern Huffman::ENTRY huffenc_dcc[10];
extern Huffman::ENTRY huffenc_acy[256];
extern Huffman::ENTRY huffenc_acc[256];

// プロトタイプ 
static void AppendFormat(std::string &out, const char *fmt, ...);
static void AppendDcy(std::string &out);
static void AppendDcc(std::string &out);
static void AppendAcy(std::string &out);
static void AppendAcc(std::string &out);


//--------------------------------------------------------------------------------------------------
// AppendFormat
// Desc		: 文字列にフォーマット付き文字列を追加する 
// Param	: 追加先 
//			: フォーマット 
//			: パラメータ 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
static void AppendFormat(std::string &out, const char *fmt, ...)
{
	static char tmp[4096];
	va_list ap;
	va_start(ap, fmt);
	vsprintf(tmp, fmt, ap);
	va_end(ap);
	out += tmp;
}
//--------------------------------------------------------------------------------------------------
// AppendDcy
// Desc		: 文字列にデコード用Dcyテーブルを追加 
// Param	: 追加先 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
static void AppendDcy(std::string &out)
{
	// 変数定義 
	out += "// dcy\n";
	out += "Huffman::ENTRY huffdec_dcy[512] = {\n";

	// 長さが9bitのため 
	s32 num = sizeof(huffenc_dcy) / sizeof(Huffman::ENTRY);
	for (s32 bits = 0; bits < (1 << 9); bits++) {
		for (s32 i = 0; i < num; i++) {
			Huffman::ENTRY *e = &huffenc_dcy[i];
			u16 input = bits >> (9 - e->len);
			if (input == e->code) {
				if (i == 11) {
					// 量子化係数 
					// 0x10を足し込んで、長さは5+4bitで9bitとする 
					u8 coef = (bits & 0xf) + 0x10;
					u8 len = e->len + 4;
					AppendFormat(out, "\t{0x%02x, %d},\t// 0x%03x\n", coef, len, bits);
				}
				else if (i == 10) {
					// NRは0xf決め打ち 
					AppendFormat(out, "\t{0x0f, %d},\t// 0x%03x\n", e->len, bits);
				}
				else {
					AppendFormat(out, "\t{0x%02x, %d},\t// 0x%03x\n", i, e->len, bits);
				}
				break;
			}
		}
	}
	out += "};\n\n";
}
//--------------------------------------------------------------------------------------------------
// AppendDcc
// Desc		: 文字列にデコード用Dccテーブルを追加 
// Param	: 追加先 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
static void AppendDcc(std::string &out)
{
	// 変数定義 
	out += "// dcc\n";
	out += "Huffman::ENTRY huffdec_dcc[256] = {\n";

	// 長さが8bitのため 
	s32 num = sizeof(huffenc_dcc) / sizeof(Huffman::ENTRY);
	for (s32 bits = 0; bits < (1 << 8); bits++) {
		for (s32 i = 0; i < num; i++) {
			Huffman::ENTRY *e = &huffenc_dcc[i];
			u16 input = bits >> (8 - e->len);
			if (input == e->code) {
				AppendFormat(out, "\t{0x%02x, %d},\t// 0x%03x\n", i, e->len, bits);
				break;
			}
		}
	}
	out += "};\n\n";
}
//--------------------------------------------------------------------------------------------------
// AppendAcy
// Desc		: 文字列にデコード用Acyテーブルを追加 
// Param	: 追加先 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
static void AppendAcy(std::string &out)
{
	// 変数定義 
	out += "// acy\n";
	out += "Huffman::ENTRY huffdec_acy[4096] = {\n";

	// 長さが12bitのため 
	s32 num = sizeof(huffenc_acy) / sizeof(Huffman::ENTRY);
	for (s32 bits = 0; bits < (1 << 12); bits++) {
		u8 len = 0;
		for (s32 i = 0; i < num; i++) {
			Huffman::ENTRY *e = &huffenc_acy[i];
			if (e->len == 0) {
				continue;
			}
			u16 input = bits >> (12 - e->len);
			if (input == e->code) {
				AppendFormat(out, "\t{0x%02x, %d},\t// 0x%03x\n", i, e->len, bits);
				break;
			}
		}
	}
	out += "};\n\n";
}
//--------------------------------------------------------------------------------------------------
// AppendAcc
// Desc		: 文字列にデコード用Accテーブルを追加 
// Param	: 追加先 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
static void AppendAcc(std::string &out)
{
	// 変数定義 
	out += "// acc\n";
	out += "Huffman::ENTRY huffdec_acc[4096] = {\n";

	// 長さが12bitのため 
	s32 num = sizeof(huffenc_acc) / sizeof(Huffman::ENTRY);
	for (s32 bits = 0; bits < (1 << 12); bits++) {
		for (s32 i = 0; i < num; i++) {
			Huffman::ENTRY *e = &huffenc_acc[i];
			if (e->len == 0) {
				continue;
			}
			u16 input = bits >> (12 - e->len);
			if (input == e->code) {
				AppendFormat(out, "\t{0x%02x, %d},\t// 0x%03x\n", i, e->len, bits);
				break;
			}
		}
	}
	out += "};\n\n";
}


//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ 
// Param	: おまじない 
// Return	: おまじない 
//--------------------------------------------------------------------------------------------------
int main(int argc, char *argv[])
{
	std::string output;
	if (argc < 2) {
		output = std::string("huffdec_tbl.cpp");
	}
	else {
		output = std::string(argv[1]);
	}

	// 文字列生成 
	std::string buff;
	buff += "// huffdec_tbl.cpp\n";
	buff += "// rainbow picture huffman table for decoding\n";
	buff += "// this file is auto generated by huffdec_tbl_gen\n";
	buff += "#include \"huffman.h\"\n";
	buff += "\n";
	AppendDcy(buff);
	AppendDcc(buff);
	AppendAcy(buff);
	AppendAcc(buff);

	// 出力 
	FILE *fp = fopen(output.c_str(), "wb");
	if (fp) {
		fwrite(buff.data(), buff.size(), 1, fp);
		fclose(fp);
	}
	return (0);

}
