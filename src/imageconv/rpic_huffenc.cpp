//---------------------------------------------------------------------------------------------------
// File		: rpic_huffenc.cpp
// Desc		: ハフマン符号化 
//---------------------------------------------------------------------------------------------------
#include "rpic_huffenc.h"
#include <stdio.h>
#include <stdlib.h>

namespace RPIC {

//---------------------------------------------------------------------------------------------------
// HuffmanEncoder
// Desc		: コンストラクタ 
// Param	: 書き込み先 
// Return	: なし 
//---------------------------------------------------------------------------------------------------
HuffmanEncoder::HuffmanEncoder(BitWriter *bw)
{
	mWriter = bw;

	// ハフマンテーブルを渡しておく 
	SetupEncodeTable();

	// 差分 
	mPrevDc[0] = 0;
	mPrevDc[1] = 0;
	mPrevDc[2] = 0;
}
//---------------------------------------------------------------------------------------------------
// ~HuffmanEncoder
// Desc		: デストラクタ 
// Param	: なし  
// Return	: なし 
//---------------------------------------------------------------------------------------------------
HuffmanEncoder::~HuffmanEncoder()
{
}
//---------------------------------------------------------------------------------------------------
// writeNRL
// Desc		: NRLを書き込む 
// Param	: スキップ数  
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::writeNRL(s32 skipCount)
{
	// NRLコード: huffenc_dcy[10]
	const ENTRY *dc = &mDcyTable[10];
	mWriter->writeBits(dc->code, dc->len);
	//printf("WriteDC: %x, %d, bitpos=%d\n", dc->code, dc->len, mWriter->bitPosition());

	// ACでスキップ数を出力する 
	// zr=skipCount-1, acBits=1, ac=1（ダミー）
	s32 code, len;
	GetHuffmanCode_ac(&code, &len, 1, 1, skipCount-1, mAcyTable);
	mWriter->writeBits(code, len);
	//printf("WriteAC: %x, %d, bitpos=%d\n", code, len, mWriter->bitPosition());
}
//---------------------------------------------------------------------------------------------------
// writeQuantumTable
// Desc		: 量子化テーブルを書き込む 
// Param	: 量子化テーブル 
//			: 係数 
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::writeQuantumTable(u8 *qt)
{
	// ヘッダのトップにテーブルを書き出す 
	for (s32 i = 0; i < 128; i++) {
		mWriter->writeByte(qt[i]);
	}
}
//---------------------------------------------------------------------------------------------------
// writeQuantumCoef
// Desc		: 量子化係数を書き込む 
// Param	: 係数 
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::writeQuantumCoef(u8 coef)
{
	// 係数0-15のハフマン値を書き出す 
	s32 code, len;
	GetHuffmanCode_quantum(&code, &len, coef);
	mWriter->writeBits(code, len);
	//printf("WriteDC: %x, %d, bitpos=%d\n", code, len, mWriter->bitPosition());
}
//---------------------------------------------------------------------------------------------------
// compress
// Desc		: DCT値の符号化 
// Param	: y1 [64]
//			: y2 [64]
//			: y3 [64]
//			: y4 [64]
//			: u [64]
//			: v [64]
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::compress(s32 *y1, s32 *y2, s32 *y3, s32 *y4, s32 *u, s32 *v)
{
	s32 start = mWriter->bitPosition();

	s32 *dct_y[4] = {y1, y2, y3, y4};
	s32 *dct_c[2] = {u, v};

	// y 
	for (s32 i = 0; i < 4; i++) {
		//printf(">> Y%d\n", i);
		WriteDc(dct_y[i], &mPrevDc[0], mDcyTable);
		WriteAc(dct_y[i], mAcyTable);
	}

	// c
	for (s32 i = 0; i < 2; i++) {
		//printf(">> C%d\n", i);
		WriteDc(dct_c[i], &mPrevDc[1+i], mDccTable);
		WriteAc(dct_c[i], mAccTable);
	}
	s32 end = mWriter->bitPosition();
	//printf("start=%d, end=%d, num=%d\n", start, end, end - start);
}
//---------------------------------------------------------------------------------------------------
// terminate
// Desc		: 閉じる 
// Param	: なし 
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::terminate()
{
	mWriter->flushBits();
}
//---------------------------------------------------------------------------------------------------
// private
//---------------------------------------------------------------------------------------------------
// WriteDc
// Desc		: DC値の書き込み 
// Param	: DCT値 
//			: 前のDC値 
//			: 参照テーブルのアドレス  
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::WriteDc(s32 *dct, s32 *prev, const ENTRY *dcTable)
{
	s32 dc = dct[0] - *prev;
	s32 bits = GetNumOfBits(dc);
	if (dc < 0) {
		bits = GetNumOfBits(-dc);
		dc += ((1 << bits) - 1);
	}
	//printf("%d-%d=%d, numBits=%d\n", dct[0], *prev, dc, bits);

	// エンコードデータをハフマンコードで取得して書き込む  
	s32 code, len; 
	GetHuffmanCode_dc(&code, &len, bits, dc, dcTable);
	mWriter->writeBits(code, len);
	//printf("WriteDC: %x, %d, bitpos=%d\n", code, len, mWriter->bitPosition());

	// 代入 
	*prev = dct[0];
}
//---------------------------------------------------------------------------------------------------
// WriteAc
// Desc		: AC値(Y)の書き込み 
// Param	: DCT値 
//			: 参照テーブルのアドレス 
// Return	: なｈ 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::WriteAc(s32 *dct, const ENTRY *acTable)
{
	s32 code, len;
	s32 last_nonzero = -1;

	// 非ゼロ係数があるかどうか 
	for (s32 i = 63; i >= 1; i--) {
		if (dct[ZigzagScan(i)] != 0) {
			last_nonzero = i;
			break;
		}
	}

	// 全部0ならEOBを出力して終了 
	if (last_nonzero == -1) {
		GetHuffmanCode_ac(&code, &len, 0, 0, 0, acTable);
		mWriter->writeBits(code, len);
		//printf("writeEOB: %x, %d, bitpos=%d\n", code, len, mWriter->bitPosition());
		return;
	}

	// 係数処理 
	s32 zr = 0;
	for (s32 i = 1; i <= last_nonzero; i++) {
		s32 ac = dct[ZigzagScan(i)];

		// ZRL？ 
		if (ac == 0) {

			// 16超えたら書き出し  
			if (++zr == 16) {
				GetHuffmanCode_ac(&code, &len, 0, 0, 1, acTable);
				mWriter->writeBits(code, len);
				//printf("WriteAC: %x, %d, bitpos=%d\n", code, len, mWriter->bitPosition());
				zr = 0;
			}
		}
		else {

			// AC係数とゼロランの書き出し 
			s32 bits = GetNumOfBits(ac);
			if (ac < 0) {
				bits = GetNumOfBits(-ac);
				ac += ((1 << bits) - 1);
			}

			// 書き出し 
			GetHuffmanCode_ac(&code, &len, bits, ac, zr, acTable);
			mWriter->writeBits(code, len);
			//printf("WriteAC: %x, %d, bitpos=%d\n", code, len, mWriter->bitPosition());

			// クリア 
			zr = 0;

		}
	}

	// 64に達していない時のみEOB
	if (last_nonzero < 63) {
		GetHuffmanCode_ac(&code, &len, 0, 0, 0, acTable);
		mWriter->writeBits(code, len);
		//printf("writeEOB: %x, %d, bitpos=%d\n", code, len, mWriter->bitPosition());
	}
}
//---------------------------------------------------------------------------------------------------
// GetHuffmanCode_nr
// Desc		: NRを指すハフマンコードを取得する 
// Param	: ハフマンコードを受け取るポインタ 
//			: ハフマンコードのビット長を受け取るポインタ 
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::GetHuffmanCode_nr(s32 *code, s32 *len)
{
}
//---------------------------------------------------------------------------------------------------
// GetHuffmanCode_quantum
// Desc		: 量子化を指すハフマンコードを取得する 
// Param	: ハフマンコードを受け取るポインタ 
//			: ハフマンコードのビット長を受け取るポインタ 
//			: 量子化係数 
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::GetHuffmanCode_quantum(s32 *code, s32 *len, s32 coef)
{
	// QuatumnCoefはdcyテーブルの11にある 
	// ceofをエンコードする 
	// coefは0-15の4bit
	const ENTRY *e = &mDcyTable[11];

	// 0x10加算する必要がある。
	coef = (coef & 0xf) + 0x10;

	// 設定 
	// 9bitにする 
	*code = (e->code << 4) | coef;
	*len = e->len + 4;
}
//---------------------------------------------------------------------------------------------------
// GetHuffmanCode_dc
// Desc		: DC値を指すハフマンコードを取得する 
// Param	: ハフマンコードを受け取るポインタ 
//			: ハフマンコードのビット長を受け取るポインタ 
//			: 指定のDC値のビット長 
//			: DC値 
//			: 参照するハフマンテーブル 
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::GetHuffmanCode_dc(
	s32 *code, s32 *len, u8 dcBits, s32 dc, const ENTRY *dcTable)
{
	const ENTRY *e = &dcTable[dcBits];
	*code = (e->code << dcBits) | (dc & ((1 << dcBits) - 1));
	*len = e->len + dcBits;
}
//---------------------------------------------------------------------------------------------------
// GetHuffmanCode_ac
// Desc		: AC値を指すハフマンコードを取得する 
// Param	: ハフマンコードを受け取るポインタ 
//			: ハフマンコードのビット長を受け取るポインタ 
//			: 指定のAC値のビット長 
//			: AC値 
//			: ゼロラン値 
//			: 参照するハフマンテーブル 
// Return	: なし 
//---------------------------------------------------------------------------------------------------
void HuffmanEncoder::GetHuffmanCode_ac(
	s32 *code, s32 *len, u8 acBits, s32 ac, s32 zr, const ENTRY *acTable)
{
	s32 acCode = ((zr & 0xf) << 4) | (acBits & 0xf);
	const ENTRY *e = &acTable[acCode];
	*code = (e->code << acBits) | (ac & ((1 << acBits) - 1));
	*len = e->len + acBits;
}

}	// RPIC

