//--------------------------------------------------------------------------------------------------
// File		: rpic_bitreader.cpp
// Desc		: ビットリーダー 
//--------------------------------------------------------------------------------------------------
#include "rpic_bitreader.h"
#include <string.h>
#include <vector>
#include <stdio.h>
#include <stdlib.h>

namespace RPIC {

//--------------------------------------------------------------------------------------------------
// BitReader
// Desc		: コンストラクタ 
// Param	: データアドレス 
//			: データサイズ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
BitReader::BitReader(u8 *addr, u32 size)
{
	// スタッフィングを適用するためのテンポラリ 
	std::vector<u8> tmp;
	for (s32 i = 0; i < (s32)size; i++) {
		u8 data = addr[i];
		tmp.push_back(data);
#if 1
		if (data == 0xff) {
			if ((i+1) < (s32)size) {
				i++;
				//printf("stuffing at offset=%d, total_size=%d, value=%x\n", i, size, addr[i]);
			}
		}
#endif
	}

	// ダミー2byteを取り除く 
	tmp.pop_back();
	tmp.pop_back();

	// バッファ作成 
	mBuffer = new u8[tmp.size()];
	memcpy(mBuffer, tmp.data(), tmp.size());

	// 初期化 
	mNumBits = tmp.size() * 8;
	mBitPos = 0;
	//printf("bit_block_size=%d, bits=%d\n", tmp.size(), mNumBits);
}
//--------------------------------------------------------------------------------------------------
// ~BitReader
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
BitReader::~BitReader()
{
	delete[] mBuffer;
}

//--------------------------------------------------------------------------------------------------
// peek
// Desc		: 覗き見 
// Param	: ビット数  
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u32 BitReader::peek(u32 bits)
{
	u32 value = 0;
	u32 pos = mBitPos;
	for (u32 i = 0; i < bits; i++) {
		u32 bit = 0;
		if (pos < mNumBits) {
			u32 byteIndex = pos / 8;
			u32 bitIndex = 7 - (pos % 8);
			bit = (mBuffer[byteIndex] >> bitIndex) & 1;
		}
		// pos >= mNumBitsの場合は、bit=0のまま（範囲外を0埋め） 
		value = (value << 1) | bit;
		pos++;

		/*
		if (pos >= mNumBits) {
			//fprintf(stderr, "BitReader: peek(%d) overflow. %d/%d\n", bits, mBitPos, mNumBits);
			return (0);
		}
		u32 byteIndex = pos / 8;
		u32 bitIndex = 7 - (pos % 8);
		value = (value << 1) | ((mBuffer[byteIndex] >> bitIndex) & 1);
		pos++;
		*/
	}
	return (value & ((1u << bits) -1));
}
//--------------------------------------------------------------------------------------------------
// skip
// Desc		: 進める 
// Param	: ビット数  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void BitReader::skip(u32 bits)
{
	if ((mBitPos + bits) >= mNumBits) {
		//printf("BitReader: skip bit overflow.\n");
		mBitPos = mNumBits;
		//exit(-1);
	}
	else {
		mBitPos += bits;
	}
}

}	// RPIC

