//--------------------------------------------------------------------------------------------------
// File		: rpic_rle.cpp
// Desc		: ランレングスエンコード 
//--------------------------------------------------------------------------------------------------
#include "rpic_rle.h"
#include <stdio.h>
#include <string.h>

namespace RPIC {


//--------------------------------------------------------------------------------------------------
// RLE
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RLE::RLE()
{
}
//--------------------------------------------------------------------------------------------------
// ~RLE
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RLE::~RLE()
{
}
//--------------------------------------------------------------------------------------------------
// encode
// Desc		: 指定ブロックを符号化する 
// Param	: ブロック番号（0-14） 
//			: 対象イメージ（ピクセルあたり16bit） 
//			: パレットのビット深度 
// Return	: ブロックデータ 
//--------------------------------------------------------------------------------------------------
Exporter::RLEBlock *RLE::encode(s32 index, Image *input, u32 clutBpp)
{
	// 管理ブロック 
	Exporter::RLEBlock *block = new Exporter::RLEBlock(clutBpp);

	// 16ラスターぶんカウントする 
	// イメージデータはピクセルあたり16bit
	u8 *addr = input->data();
	u32 blockTop = index * 16 * input->pitch();
	for (s32 i = 0; i < 16; i++) {
		std::vector<u32> outBuff;
		u32 offset = blockTop + (i * input->pitch());
		CalcLineLength(outBuff, (u16*)(addr + offset), input->width());
		block->addLine(i, outBuff.data(), outBuff.size());
		mCodeData.insert(mCodeData.end(), outBuff.begin(), outBuff.end());
	}

	// ブロックターミネーション 
	block->buildData();
	return (block);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// CalcLineLength
// Desc		: ライン上のランレングスコードを生成 
// Param	: ラインイメージデータ 
//			: ライン幅 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RLE::CalcLineLength(std::vector<u32> &outBuff, u16 *src, u32 width)
{
	u16 c = 0;
	std::vector<u8> buffer;

	for (s32 i = 0; i < (s32)width; i++) {
		u8 pixel = (u8)(*src & 0xff);
		c = Process(outBuff, buffer, pixel, c);
		src++;
	}

	// 残りがある
	if ((c > 0) && !buffer.empty()) {
		u8 curr = buffer.back();
		outBuff.push_back((curr << 16) | c);
	}
}
//--------------------------------------------------------------------------------------------------
// Process
// Desc		: ランレングスの実処理 
// Param	: 書き込み先の参照 
//			: ワークバッファの参照 
//			: ピクセル 
//			: 現在の連続数 
// Return	: 現在の連続数 
//--------------------------------------------------------------------------------------------------
u16 RLE::Process(std::vector<u32> &outBuff, std::vector<u8> &buffer, u8 src, u16 c)
{
	// 新規 
	if (buffer.empty()) {
		buffer.push_back(src);
		c = 1;
	}
	else {

		// 前回と違うときは掃き出す 
		u8 curr = buffer.back();
		if (curr != src) {
	
			// 追加 
			outBuff.push_back((curr << 16) | c);
	
			// リセット 
			buffer.push_back(src);
			c = 1;
		}
		else {
			c++;
		}
	}
	return (c);
}

}	// RPIC

