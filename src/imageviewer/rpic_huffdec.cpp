//--------------------------------------------------------------------------------------------------
// File		: rpic_huffdec.h
// Desc		: ハフマンデコーダー 
//--------------------------------------------------------------------------------------------------
#include "rpic_huffdec.h"
#include <stdio.h>
#include <string.h>

namespace RPIC {


//--------------------------------------------------------------------------------------------------
// HuffmanDecoder
// Desc		: コンストラクタ 
// Param	: NRy
//			: NRu
//			: NRv
//			: 量子化係数 
//			: 量子化テーブル（ベーステーブル） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
HuffmanDecoder::HuffmanDecoder(u8 nry, u8 nru, u8 nrv, u8 qc, u8 *qt)
{
	// ヌルランYUV 
	mNRYUV[0] = nry;
	mNRYUV[1] = nru;
	mNRYUV[2] = nrv;

	// 補正値の初期値 
	mCorrYUV[0] = 0x80;
	mCorrYUV[1] = 0x80;
	mCorrYUV[2] = 0x80;

	// 量子化データ 
	mQc = qc;
	memcpy(mQt, qt, 128);
	MakeScaledInvQt();
	//printf("inital qc=%d\n", mQc);

	// 参照するテーブルのセットアップ 
	SetupDecodeTable();
}
//--------------------------------------------------------------------------------------------------
// ~HuffmanDecoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
HuffmanDecoder::~HuffmanDecoder()
{
}
//--------------------------------------------------------------------------------------------------
// decompress
// Desc		: 復号する   
// Param	: 出力データバッファのポインタ  
//			: DC値差分のバッファのポインタ  
//			: ビットリーダー 
// Return	:  0=成功  
//			: -1=失敗 
//			: -2=ビット枯渇 
//			: NRLの数 
//--------------------------------------------------------------------------------------------------
s32 HuffmanDecoder::decompress(s32 *dct_out, s32 *dc_yuv, BitReader *br)
{
	// ビット枯渇？ 
	if (br->isExhausted()) {
		//printf("exhausted!!!!!!!!!!\n");
		return (-2);
	}
	u32 start_pos = br->bitPosition();

	// ワンブロックセット=Y1,Y2,Y3,Y4,U,V

	u8 *invQ_y = &mInvQt[0x00];
	u8 *invQ_c = &mInvQt[0x40];
	s32 coef;

	// 先頭に255
	memset(dct_out, 0, sizeof(s32)*(64*6));
	dct_out[0 * 64] = 255;
	dct_out[1 * 64] = 255;
	dct_out[2 * 64] = 255;
	dct_out[3 * 64] = 255;
	dct_out[4 * 64] = 255;
	dct_out[5 * 64] = 255;

	// NRL、量子化係数の更新 
	s32 result = DecodeFrontBlock(br);
	if (result > 0) {

		// NRLだった 
		return (result);
	}

	// デフォルト補正値 
	for (s32 i = 0; i < 3; i++) {
		mCorrYUV[i] = 0x80;
	}

	// Y
	for (s32 i = 0; i < 4; i++) {
		s32 *dct = dct_out + (i * 64);

		// DC係数取得 
		coef = GetDCCoef(br, 9, mDcyTable);

		// デコード 
		dc_yuv[0] += coef;
		MakeDctTable(br, dct, dc_yuv[0], invQ_y, mAcyTable);
	}

	// C
	for (s32 i = 0; i < 2; i++) {
		s32 *dct = dct_out + ((4+i) * 64);

		// DC係数取得 
		coef = GetDCCoef(br, 8, mDccTable);

		// デコード 
		dc_yuv[1+i] += coef;
		MakeDctTable(br, dct, dc_yuv[1+i], invQ_c, mAccTable);
	}
	u32 end_pos = br->bitPosition();
	//printf("decompress: start=%d, end=%d, num=%d\n",
	//	start_pos, end_pos, end_pos - start_pos);
	return (0);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// MakeDctTable
// Desc		: 復号してDCTデータテーブルを生成する  
// Param	: ビットリーダー 
//			: DCTデータテーブルを受け取るポインタ 
//			: DC差分 
//			: 逆量子化テーブル 
//			: ハフマンテーブル 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void HuffmanDecoder::MakeDctTable(
	BitReader *br, s32 *out, s32 dc, const u8 *invQ, const Huffman::ENTRY *huffman_table)
{
	//printf("MakeDctTable start_bitpos=%d\n", br->bitPosition());

	// DC成分の逆量子化 
	out[0] = invQ[0] * dc;
	//printf("DC coef=%d, t=%d, c=%d\n", out[0], invQ[0], dc);

	// AC成分の取得と逆量子化 
	s32 count = 1;
	bool eob_detected = false;
	while (count < 64) {
		s32 count_before = count;

		// AC成分取り出し 
		u8 zr = 0;
		s32 coef = GetACCoef(br, &zr, huffman_table);
#if 0
		if (count == 1) {
			printf("AC loop start_bitpos=%d\n", br->bitPosition());
		}
#endif

		// EOB
		if ((coef == 0) && (zr == 0)) {
			while (count < 64) {
				out[ZigzagScan(count++)] = 0;
			}
			eob_detected = true;
			break;
		}
		else if ((coef == 0) && (zr == 1)) {
			// 15のzr
			zr = 0xf;
		}

		// ゼロラン 
		for (s32 i = 0; i < zr && count < 64; i++) {
			out[ZigzagScan(count++)] = 0;
		}

		// 係数をセット 
		if (count < 64) {
			u8 idx = ZigzagScan(count++);
			//out[idx] = (s16)(invQ[idx] * coef);
			out[idx] = invQ[idx] * coef;
			/*
			if (out[idx] != (s16)out[idx]) {
				printf("!!!!!!!!!!!!!!!!!!!!!!!!!!!!! scale overflow : %d, t=%d, c=%d\n",
					out[idx], invQ[idx], coef);
			}
			*/
		}
		//printf("AC zr=%d coef=%d count_before=%d count_after=%d\n", zr, coef, count_before, count);
	}
	//if (!eob_detected) {
	//	printf("could not detect EOB!!!!\n");
	//}
	//printf("MakeDctTable end_bitpos=%d\n", br->bitPosition());
}

//--------------------------------------------------------------------------------------------------
// GetDCCoef
// Desc		: DC係数を返す 
// Param	: ビットリーダー 
//			: 読み込むビット数 
//			: ハフマンテーブル 
// Return	: 係数 
//--------------------------------------------------------------------------------------------------
s32 HuffmanDecoder::GetDCCoef(BitReader *br, s32 bit_count, const Huffman::ENTRY *huffman_table)
{
	// ハフマンコード取得 
	u8 code = GetHuffmanCode(br, bit_count, huffman_table);
	s32 coef;

	// 係数取得 
	if (code < 0xf) {
		coef = GetCoef(br, code);
	}
	else {
		coef = 0xff;
	}
	return (coef);
}
//--------------------------------------------------------------------------------------------------
// GetACCoef
// Desc		: AC係数を返す 
// Param	: ビットリーダー 
//			: 係数を受け取るポインタ 
//			: ゼロランレングスのタイプを受け取るポインタ（0=EOB、1=ZRL）  
//			: ハフマンテーブル 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
s32 HuffmanDecoder::GetACCoef(BitReader *br, u8 *zr, const Huffman::ENTRY *huffman_table)
{
	u8 code, size;
	s32 bit_count;

	// ハフマンコード取得 
	code = GetHuffmanCode(br, 12, huffman_table);

	// 係数取得 
	*zr = (code & 0xf0) >> 4;
	size = code & 0x0f;

	// EOBのときは呼ばない 
	if (code == 0x00) {
		return (0);
	}

	return (GetCoef(br, size));
}

//--------------------------------------------------------------------------------------------------
// GetHuffmanCode
// Desc		: 指定したハフマンテーブルのコードを取得する 
// Param	: ビットリーダー 
//			: ハフマンテーブル 
// Return	: ハフマンコード 
//--------------------------------------------------------------------------------------------------
u8 HuffmanDecoder::GetHuffmanCode(BitReader *br, s32 bit_count, const Huffman::ENTRY *huffman_table)
{
	u32 bits = br->peek(bit_count);
	const Huffman::ENTRY *e = &huffman_table[bits];
	br->skip(e->len);
	//printf("GetHuffmanCode: peek(%d)=>tbl[%x]=>%x, skip(%d), bitpos=%d/%d, rest=%d\n",
	//	bit_count, bits, e->code, e->len, br->bitPosition(), br->numBits(), br->restBits());
	return (e->code);
}

//--------------------------------------------------------------------------------------------------
// GetCoef 
// Desc		: 係数をビットリーダーから取り出す 
// Param	: ビットリーダー 
//			: 読み込みビット数 
// Return	: 係数 
//--------------------------------------------------------------------------------------------------
s32 HuffmanDecoder::GetCoef(BitReader *br, s32 bit_count)
{
	u32 result = (s32)br->peek(bit_count);

	// 正の数と負の数に戻す 
	// ビット数の半数より下が負の数 
	s32 coef = result;
	if (bit_count) {
		u32 bound = (1 << ((u32)bit_count - 1));
		if (result < bound) {
			coef = result + (1 - (1 << bit_count));
		}
	}
	br->skip(bit_count);
	//printf("GetHuffmanCoef: coef=%d, skip(%d), bitpos=%d/%d, rest=%d\n",
	//	coef, bit_count, br->bitPosition(), br->numBits(), br->restBits());
	return (coef);
}
//--------------------------------------------------------------------------------------------------
// DecodeFrontBlock
// Desc		: ワンブロックセット前のブロック処理 
// Param	: ビットリーダー 
// Return	:  0=ワンブロックセットへ  
//			: !0=NRLのスキップ数 
//--------------------------------------------------------------------------------------------------
s32 HuffmanDecoder::DecodeFrontBlock(BitReader *br)
{
	// NRL、量子化係数更新以外は抜ける 
	for (;;) {

		// 覗く 
		u32 bits = br->peek(9);

		// コードをチェックする 
		Huffman::ENTRY *e = &mDcyTable[bits];

		if (e->code == 0xf) {

			// ヌルランなら取り出して抜けてしまう 
			//printf("NRL is hit!\n");
			s32 skipCount = GetNRL(br);

			// 補正値にヌルランカラーをぶっこむ 
			// MSBを反転する 
			for (s32 i = 0; i < 3; i++) {
				mCorrYUV[i] = mNRYUV[i] ^ 0x80;
			}

			// NRLのときはスキップ数 
			return (skipCount);
		}
		else if (e->code >= 0x10) {

			// 逆量子化係数なら処理する 
			// 量子化テーブル更新 
			// 逆量子化係数は、ワンブロックセットの前に１つだけ置くことができます。 
			// セットした逆量子化係数は次のワンブロックセットより有効になります。
			UpdateInvQuantumTable(br);
		}
		else {

			// 上記以外なら抜ける 
			break;
		}
	}

	// ワンブロックセットへ 
	return (0);
}
//--------------------------------------------------------------------------------------------------
// GetNRL
// Desc		: NRLかどうか。
// Param	: ビットリーダー 
// Return	: NRLでスキップする数  
//--------------------------------------------------------------------------------------------------
s32 HuffmanDecoder::GetNRL(BitReader *br)
{
	// NRLコードを消費 
	GetHuffmanCode(br, 9, mDcyTable);

	// スキップ数をAC係数から取得する 
	// 0-15で返ってくるので1足し込んでおく 
	u8 zeroes = 0;
	GetACCoef(br, &zeroes, mAcyTable);
	return ((s32)zeroes + 1);
}
//--------------------------------------------------------------------------------------------------
// UpdateInvQuantumTable
// Desc		: 逆量子化テーブルを更新する 
// Param	: ビットリーダー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void HuffmanDecoder::UpdateInvQuantumTable(BitReader *br)
{
	u8 code = GetHuffmanCode(br, 9, mDcyTable);
	u8 coef = code - 0x10;

	// 更新 
	//printf("UpdateInvQuantumTable old_qc=%d, new_qc=%d\n", mQc, coef);
	if (mQc != coef) {
		mQc = coef;

		// 逆量子化テーブル値と逆量子化係数との乗算をし、その結果を４分の１倍する 
		MakeScaledInvQt();
	}
}
//--------------------------------------------------------------------------------------------------
// MakeScaledInvQt
// Desc		: スケール後の逆量子化テーブルを設定する 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void HuffmanDecoder::MakeScaledInvQt()
{
	// 逆量子化係数をゼロ（=0000）にセットした場合には、
	// 逆量子化係数と逆量子化テーブルの演算結果を強制的に１（=01H）にします。
	// また、C用の逆量子化テーブルのDC部（アドレス40H）に対しては、
	// 例外的に逆量子化係数値によらず、N=1として計算されます。

	// Y
	for (s32 i = 0x00; i < 0x40; i++) {
		s32 val = (mQt[i] * mQc) >> 2;
		if (val < 1) {
			val = 1;
		}
		if (val > 0xfe) {
			val = 0xfe;
		}
		mInvQt[i] = val;
	}

	// C
	for (s32 i = 0x40; i < 0x80; i++) {
		s32 val;
		if (i == 0x40) {
			val = mQt[i] >> 2;	// C DCはmQc無視 
		}
		else {
			val = (mQt[i] * mQc) >> 2;
		}
		if (val < 1) {
			val = 1;
		}
		if (val > 0xfe) {
			val = 0xfe;
		}
		mInvQt[i] = val;
	}
}
}	// RPIC
