//--------------------------------------------------------------------------------------------------
// File		: raindec.cpp
// Desc		: HuC6271用イメージデコーダ 
//--------------------------------------------------------------------------------------------------
#include "raindec.h"
#include "rpic_bitreader.h"
#include "rpic_huffdec.h"
#include "rpic_idct.h"
#include "c62img.h"
#include <stdio.h>
#include <string.h>
#include <vector>

// フォーマット定義 
#define	RPIC_FORMAT_DCT	(0xff)
#define	RPIC_FORMAT_128	(0xf3)
#define	RPIC_FORMAT_64	(0xf2)
#define	RPIC_FORMAT_32	(0xf1)
#define	RPIC_FORMAT_16	(0xf0)

//--------------------------------------------------------------------------------------------------
// RainbowDecoder
// Desc		: コンストラクタ 
// Param	: GPU描画を行うかどうか  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RainbowDecoder::RainbowDecoder(bool renderWithGpu)
{
	mIDct = new RPIC::IDct(renderWithGpu);
	mIDct->init();

	// RRAM
	// 実際とは違う解釈で作っている 
	mRRam = new RPIC::RRam();
}
//--------------------------------------------------------------------------------------------------
// ~RainbowDecoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RainbowDecoder::~RainbowDecoder()
{
	delete mIDct;
	delete mRRam;
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: デコードしてビットマップにする 
// Param	: イメージファイル  
//			: CLUTファイル 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowDecoder::exec(u8 *image, u8 *clut)
{
	C62IMAGEHEADER *header = (C62IMAGEHEADER*)image;
	u8 kr_block_num = header->parameter[0];
	u8 NRy = header->parameter[1] ^ 0x80;	// 128を中心に反転 
	u8 NRu = header->parameter[2] ^ 0x80;	// 128を中心に反転 
	u8 NRv = header->parameter[3] ^ 0x80;	// 128を中心に反転 
	u8 bpp = header->bpp;
	u8 *imageTop = image + sizeof(C62IMAGEHEADER);
	u8 *clutTop = nullptr;
	u8 clutNum;

	// 情報 
	mWidth = header->width; 
	mHeight = header->height;

	// KRブロックサイズをクランプする 
	// このビュワーでは0-14をその範囲とする 
	if (kr_block_num > 15) {
		kr_block_num = 15;
		mHeight = kr_block_num * 16;
	}

	// rram
	mRRam->reset();

	// Clut
	if (clut) {
		C62IMAGEHEADER *clutHeader = (C62IMAGEHEADER*)clut;
		clutNum = clutHeader->width;	
		clutTop = clut + sizeof(C62IMAGEHEADER);
	}
	else {
		if (bpp <= 8) {
			fprintf(stderr, "bpp(%d) needs clut.\n", bpp);
			return (-1);
		}
	}
	
	// dct
	s32 result;
	if (bpp <= 8) {
		result = CreateImageFromRLE(imageTop, clutTop, clutNum, kr_block_num);
	}
	else {
		result = CreateImageFromDCT(imageTop, kr_block_num, NRy, NRu, NRv);
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// execAndTransfer
// Desc		: デコード後ピクセルシェーダに転送 
// Param	: フレーム番号 
//			: イメージファイル  
//			: CLUTファイル 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowDecoder::execAndTransfer(s32 frame, u8 *image, u8 *clut)
{
	C62IMAGEHEADER *header = (C62IMAGEHEADER*)image;
	u8 kr_block_num = header->parameter[0];
	u8 NRy = header->parameter[1] ^ 0x80;	// 128を中心に反転 
	u8 NRu = header->parameter[2] ^ 0x80;	// 128を中心に反転 
	u8 NRv = header->parameter[3] ^ 0x80;	// 128を中心に反転 
	u8 bpp = header->bpp;
	u8 *imageTop = image + sizeof(C62IMAGEHEADER);
	u8 *clutTop = nullptr;
	u8 clutNum;

	// 情報 
	mWidth = header->width; 
	mHeight = header->height;

	// rram
	mRRam->reset();

	// Clut
	if (clut) {
		header = (C62IMAGEHEADER*)clut;
		clutNum = header->width;	
		clutTop = clut + sizeof(C62IMAGEHEADER);
	}
	
	// dct
	s32 result;
	if (bpp <= 8) {
		result = DecodeAndTransRLE(frame, imageTop, clutTop, clutNum, kr_block_num);
	}
	else {
		result = DecodeAndTransDCT(frame, imageTop, kr_block_num, NRy, NRu, NRv);
	}
	return (result);

}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// CreateImageFromDCT
// Desc		: DCT圧縮からビットマップイメージを生成する 
// Param	: RPICのイメージの先頭アドレス 
//			: ブロック数 
//			: ヌルランy
//			: ヌルランu
//			: ヌルランv
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowDecoder::CreateImageFromDCT(u8 *imageTop, u8 kr_block_num, u8 NRy, u8 NRu, u8 NRv)
{
	u8 *decodedData = DecodeDCT(imageTop, kr_block_num, NRy, NRu, NRv);
	if (!decodedData) {
		return (-1);
	}

	mPitch = ALIGN(mWidth * 3, 4);
	mData = new u8[mPitch * mHeight];

	// ブロックあたり256x16ラスター
	const u32 BLOCK_SIZE = sizeof(u32) * 256 * 16;
	for (s32 i = 0; i < (s32)kr_block_num; i++) {
		u32 *blockTop = (u32*)(decodedData + (i * BLOCK_SIZE));
		u32 destBlockIndex = i * (mPitch * 16);

		// 16ラスター分 
		for (s32 y = 0; y < 16; y++) {
			u8 *dest = mData + destBlockIndex + (y * mPitch);

			// 横幅ピクセル 
			for (s32 x = 0; x < mWidth; x++) {

				// カラーを取り出す 
				u32 yuv = blockTop[(y * mWidth) + x];
				u32 rgb = YUV24ToRGB(yuv);
				//memcpy(dest, &rgb, 3);
				WriteBGR(dest, rgb);
				dest += 3;
			}
		}

	}
	delete[] decodedData;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// CreateImageFromRLE
// Desc		: RLE圧縮からビットマップイメージを生成する 
// Param	: RPICのデータの先頭アドレス 
//			: CLUTファイルのデータの先頭アドレス 
//			: CLUT数 
//			: ブロック数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowDecoder::CreateImageFromRLE(u8 *imageTop, u8 *clutTop, s32 clutNum, u8 kr_block_num)
{
	// デコード 
	s32 format;
	u8 *decodedData = DecodeRLE(imageTop, kr_block_num, &format);

	// 何ビット？ 
	s32 bpp;
	switch (format) {
	case RPIC_FORMAT_128: bpp = 7; break;
	case RPIC_FORMAT_64: bpp = 6; break;
	case RPIC_FORMAT_32: bpp = 5; break;
	case RPIC_FORMAT_16: bpp = 4; break;
	default:
		fprintf(stderr, "invalid rpic format.:%d\n", format);
		return (-1);
	}

	// パレットサイズは大丈夫？ 
	if (clutNum < (1 << bpp)) {
		if (clutTop) {
			fprintf(stderr, "invalid clut size.\n");
		}
		else {
			fprintf(stderr, "not load clut file.\n");
		}
		return (-1);
	}

	// ビットマップイメージ作成 
	// 24bitで作る 
	mPitch = ALIGN(mWidth * 3, 4);
	mData = new u8[mPitch * mHeight];

	// ブロックあたり256x16ラスター
	const u32 BLOCK_SIZE = sizeof(u32) * 256 * 16;
	u16 *clut = (u16*)clutTop;
	for (s32 i = 0; i < (s32)kr_block_num; i++) {
		u32 *blockTop = (u32*)(decodedData + (i * BLOCK_SIZE));
		u32 destBlockIndex = i * (mPitch * 16);

		// 16ラスター分 
		for (s32 y = 0; y < 16; y++) {
			u8 *dest = mData + destBlockIndex + (y * mPitch);

			// 横幅ピクセル 
			for (s32 x = 0; x < mWidth; x++) {

				// パレットからカラーを取り出す 
				u32 plttIndex = blockTop[(y * mWidth) + x];

				// イメージにコピー 
				u32 rgb = YUV16ToRGB(clut[plttIndex]);
				WriteBGR(dest, rgb);
				dest += 3;
			}
		}
	}
	delete[] decodedData;
	return (0);
}

//--------------------------------------------------------------------------------------------------
// DecodeDCT
// Desc		: DCT圧縮の伸長を行う 
// Param	: RPICのデータの先頭アドレス 
//			: ブロックデータを受け取るポインタ 
//			: ブロック数 
//			: ヌルランy
//			: ヌルランu
//			: ヌルランv
// Return	: デコード後のデータポインタ  
//--------------------------------------------------------------------------------------------------
u8 *RainbowDecoder::DecodeDCT(u8 *addr, u8 kr_block_num, u8 NRy, u8 NRu, u8 NRv)
{
	// ハフマン復号したブロックデータリストを取得する 
	std::vector<RPIC::DctMcuBlock*> dctMcuBlocks;
	for (s32 i = 0; i < (s32)kr_block_num; i++) {
		//printf("------ kr_block[%d]\n", i);
		RPIC::DctMcuBlock *dctBlock = nullptr;
		s32 offset = DecodeMcuBlock(&dctBlock, -1, addr, NRy, NRu, NRv);
		if (offset <= 0) {
			for (s32 j = 0; j < (s32)dctMcuBlocks.size(); j++) {
				delete dctMcuBlocks[j];
			}
			return (nullptr);
		}
		dctMcuBlocks.push_back(dctBlock);
		addr += offset;
	}

	// IDCTに入力バッファを作成する 
	float *dct_buffer = new float[6 * 64 * 16 * kr_block_num];
	s32 *mcu_corr_yuv_buffer = new s32[16 * kr_block_num];
	{
		float *p1 = dct_buffer;
		s32 *p2 = mcu_corr_yuv_buffer;
		for (s32 i = 0; i < (s32)kr_block_num; i++) {
			RPIC::DctMcuBlock *block = dctMcuBlocks[i];
			for (s32 j = 0; j < 16; j++) {
				RPIC::DctMcu *mcu = block->mcu(j);

				// dct
				memcpy(p1, mcu->data(), sizeof(float)*6*64);
				p1 += (6*64);

				// 補正カラー 
				u8 corr_y = mcu->correct_yuv()[0];
				u8 corr_u = mcu->correct_yuv()[1];
				u8 corr_v = mcu->correct_yuv()[2];
				*p2 = (corr_y << 16) | (corr_u << 8) | corr_v;
				p2++;
			}
		}
	}

	// IDCT出力バッファを作成する  
	u32 *idct_buffer = new u32[4 * 64 * 16 * kr_block_num];
	memset(idct_buffer, 0, sizeof(u32) * 4 * 64 * 16 * kr_block_num);

	// IDCT
	s32 result = mIDct->exec(
		idct_buffer,
		dct_buffer,
		mcu_corr_yuv_buffer,
		kr_block_num);

	// ワークを破棄 
	for (s32 i = 0; i < (s32)dctMcuBlocks.size(); i++) {
		delete dctMcuBlocks[i];
	}
	delete[] dct_buffer;
	delete[] mcu_corr_yuv_buffer;

	// 失敗したらnull 
	if (result < 0) {
		delete[] idct_buffer;
		return (nullptr);
	}
	return ((u8*)idct_buffer);
}
//--------------------------------------------------------------------------------------------------
// DecodeRLE
// Desc		: RLE圧縮の伸長を行う 
// Param	: RPICのデータの先頭アドレス 
//			: ブロック数 
//			: イメージフォーマットを受け取るポインタ  
// Return	: デコード後のデータポインタ  
//--------------------------------------------------------------------------------------------------
u8 *RainbowDecoder::DecodeRLE(u8 *addr, u8 kr_block_num, s32 *format)
{
	const u32 BLOCK_SIZE = sizeof(u32) * 256 * 16;
	const u32 DATA_SIZE = kr_block_num * BLOCK_SIZE;
	u8 *decodedData = new u8[DATA_SIZE];
	*format = -1;
	
	// 0クリア 
	memset(decodedData, 0, DATA_SIZE);

	// デコード 
	u8 *kr_addr = addr;
	for (s32 i = 0; i < (s32)kr_block_num; i++) {
		u32 *block = (u32*)(decodedData + (i * BLOCK_SIZE));
		u16 *kr_head = (u16*)kr_addr;
		s32 size = 0;

		// ブロックヘッダのチェック 
		if (((kr_head[0] & 0xff00) >> 8) == 0xff) {
			s32 fmt_type = kr_head[0] & 0x3;
			s32 bpp = (4 + fmt_type);
			s32 bit_shift = 4 - fmt_type;
			s32 count_mask = (1 << bit_shift) - 1;
			s32 code_mask = ((1 << bpp) - 1) << bit_shift;
			s32 block_size = (u32)kr_head[1];
			s32 check = 0;

			// フォーマットを保存しておく 
			if (*format < 0) {
				*format = kr_head[0] & 0xff;
			}

			// コピー 
			kr_addr += 4;
			while (block_size > 0) {
				u8 code = (kr_addr[0] & code_mask) >> bit_shift;
				u16 count = (kr_addr[0] & count_mask);

				// 連続数が0のときはアンパックモード 
				if (count == 0) {
					count = kr_addr[1];
					kr_addr += 2;
					block_size -= 2;

					// 255のときは後ろに0x00があるので飛ばす 
					if (count == 0xff) {
						kr_addr++;
						block_size--;
						count++;
					}
					check += count;
				}
				else {
					kr_addr++;
					block_size--;
					check += count;
				}

				// コピー 
				for (s32 j = 0; j < (s32)count; j++) {
					*block = code;
					block++;
				}

				// ブロックあたりのピクセル数を満たしたらあとはダミーのはず 
				if (check >= (256*16)) {
					while (*kr_addr == 0x00) {
						kr_addr++;
						block_size--;
					}
				}
			}

		}
		else {
			fprintf(stderr, "%02x: invalid file type.\n", kr_head[0]);
			delete[] decodedData;
			return (NULL);
		}
	}
	return (decodedData);
}
//--------------------------------------------------------------------------------------------------
// DecodeAndTransDCT
// Desc		: DCT圧縮の伸長と転送を行う 
// Param	: フレーム番号 
//			: RPICのデータの先頭アドレス 
//			: ブロックデータを受け取るポインタ 
//			: ブロック数 
//			: ヌルランy
//			: ヌルランu
//			: ヌルランv
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowDecoder::DecodeAndTransDCT(s32 frame, u8 *addr, u8 kr_block_num, u8 NRy, u8 NRu, u8 NRv)
{
	//printf("frame=%d\n", frame);

	// ハフマン復号したブロックデータリストを取得する 
	std::vector<RPIC::DctMcuBlock*> dctMcuBlocks;
	for (s32 i = 0; i < (s32)kr_block_num; i++) {
		//printf("------ kr_block[%d]\n", i);
		RPIC::DctMcuBlock *dctBlock = nullptr;
		s32 offset = DecodeMcuBlock(&dctBlock, frame, addr, NRy, NRu, NRv);
		if (offset <= 0) {
			for (s32 j = 0; j < (s32)dctMcuBlocks.size(); j++) {
				delete dctMcuBlocks[j];
			}
			return (-1);
		}
		//printf("blockAddr=%p\n", dctBlock);
		dctMcuBlocks.push_back(dctBlock);
		addr += offset;
	}

	// IDCTに入力バッファを作成する 
	float *dct_buffer = new float[6 * 64 * 16 * kr_block_num];
	s32 *mcu_corr_yuv_buffer = new s32[16 * kr_block_num];
	{
		float *p1 = dct_buffer;
		s32 *p2 = mcu_corr_yuv_buffer;
		for (s32 i = 0; i < (s32)kr_block_num; i++) {
			RPIC::DctMcuBlock *block = dctMcuBlocks[i];
			for (s32 j = 0; j < 16; j++) {
				RPIC::DctMcu *mcu = block->mcu(j);

				// dct
				memcpy(p1, mcu->data(), sizeof(float)*6*64);
				/*
				if ((i == 1) && (j == 1)) {
					memset(p1, 0, sizeof(float)*6*64);
				}
				*/
				p1 += (6*64);

				// 補正カラー 
				u8 corr_y = mcu->correct_yuv()[0];
				u8 corr_u = mcu->correct_yuv()[1];
				u8 corr_v = mcu->correct_yuv()[2];
				*p2 = (corr_y << 16) | (corr_u << 8) | corr_v;
				p2++;
			}
		}
	}

	// IDCT
	// readbackしないのでidct_bufferにはnullptrを渡す 
	s32 result = mIDct->exec(
		nullptr,
		dct_buffer,
		mcu_corr_yuv_buffer,
		kr_block_num);

	// ワークを破棄 
	for (s32 i = 0; i < (s32)dctMcuBlocks.size(); i++) {
		delete dctMcuBlocks[i];
	}
	delete[] dct_buffer;
	delete[] mcu_corr_yuv_buffer;

	return (result);
}
//--------------------------------------------------------------------------------------------------
// DecodeAndTransRLE
// Desc		: RLE圧縮の伸長と転送を行う 
// Param	: フレーム番号 
//			: RPICのデータの先頭アドレス 
//			: CLUTファイルのデータの先頭アドレス 
//			: CLUT数 
//			: ブロック数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowDecoder::DecodeAndTransRLE(
	s32 frame, u8 *imageTop, u8 *clutTop, s32 clutNum, u8 kr_block_num)
{
	const u32 BLOCK_SIZE = sizeof(u32) * 256 * 16;
	const u32 DATA_SIZE = kr_block_num * BLOCK_SIZE;
	s32 format = -1;
	u8 *decodedData = new u8[DATA_SIZE];
	
	// 0クリア 
	memset(decodedData, 0, DATA_SIZE);

	// デコード 
	u8 *kr_addr = imageTop;
	for (s32 i = 0; i < (s32)kr_block_num; i++) {
		u32 *block = (u32*)(decodedData + (i * BLOCK_SIZE));
		u16 *kr_head = (u16*)kr_addr;
		s32 size = 0;

		// ブロックヘッダのチェック 
		if (((kr_head[0] & 0xff00) >> 8) == 0xff) {
			s32 fmt_type = kr_head[0] & 0x3;
			s32 bpp = (4 + fmt_type);
			s32 bit_shift = 4 - fmt_type;
			s32 count_mask = (1 << bit_shift) - 1;
			s32 code_mask = ((1 << bpp) - 1) << bit_shift;
			s32 block_size = (u32)kr_head[1];
			s32 check = 0;

			// フォーマットを保存しておく 
			if (format < 0) {
				format = kr_head[0] & 0xff;
			}

			// コピー 
			kr_addr += 4;
			while (block_size > 0) {
				u8 code = (kr_addr[0] & code_mask) >> bit_shift;
				u16 count = (kr_addr[0] & count_mask);

				// 連続数が0のときはアンパックモード 
				if (count == 0) {
					count = kr_addr[1];
					kr_addr += 2;
					block_size -= 2;

					// 255のときは後ろに0x00があるので飛ばす 
					if (count == 0xff) {
						kr_addr++;
						block_size--;
						count++;
					}
					check += count;
				}
				else {
					kr_addr++;
					block_size--;
					check += count;
				}

				// コピー 
				for (s32 j = 0; j < (s32)count; j++) {
					*block = code;
					block++;
				}

				// ブロックあたりのピクセル数を満たしたらあとはダミーのはず 
				if (check >= (256*16)) {
					while (*kr_addr == 0x00) {
						kr_addr++;
						block_size--;
					}
				}
			}

		}
		else {
			fprintf(stderr, "%02x: invalid file type.\n", kr_head[0]);
			delete[] decodedData;
			return (-1);
		}
	}

	// 何ビット？ 
	s32 bpp;
	switch (format) {
	case RPIC_FORMAT_128: bpp = 7; break;
	case RPIC_FORMAT_64: bpp = 6; break;
	case RPIC_FORMAT_32: bpp = 5; break;
	case RPIC_FORMAT_16: bpp = 4; break;
	default:
		fprintf(stderr, "invalid rpic format.:%d\n", format);
		return (-1);
	}

	// パレットサイズは大丈夫？ 
	if (clutNum < (1 << bpp)) {
		fprintf(stderr, "invalid clut size.\n");
		return (-1);
	}

	// バッファ 
	u32 pitch = mWidth * 4;
	u32 imgSize = pitch * mHeight;
	u8 *imgBuff = new u8[imgSize];
	
	// ブロックあたり256x16ラスター
	for (s32 i = 0; i < (s32)kr_block_num; i++) {
		u32 *blockTop = (u32*)(decodedData + (i * BLOCK_SIZE));
		u32 destBlockIndex = i * (pitch * 16);

		// 16ラスター分 
		for (s32 y = 0; y < 16; y++) {
			u8 *dest = imgBuff + destBlockIndex + (y * pitch);

			// 横幅ピクセル 
			for (s32 x = 0; x < mWidth; x++) {

				// パレットからカラーを取り出す 
				u32 plttIndex = blockTop[(y * mWidth) + x];
				u16 yuv16;
				memcpy(&yuv16, (u16*)clutTop + plttIndex, 2);

				// 32bitにしてイメージにコピー 
				// YUV844 -> YUV888
				u8 Y = (yuv16 & 0xff00) >> 8;
				u8 U = (yuv16 & 0x00f0) >> 4;
				u8 V = (yuv16 & 0x000f) >> 0;
				u32 yuv32 = (Y << 16) | (U << 8) | V;
				memcpy(dest, &yuv32, 4);
				dest += 4;
			}
		}
	}
	delete[] decodedData;

	// IDCT用のバッファに書き込む 
	s32 result = mIDct->writeImage(imgBuff, imgSize);

	delete[] imgBuff;
	return (result);
}
//--------------------------------------------------------------------------------------------------
// DecodeMcuBlock
// Desc		: MCUブロックをデコードする（MCUx16） 
// Param	: 出力先ポインタ  
//			: フレーム番号 
//			: 読み込み先ポインタ 
//			: ヌルランy
//			: ヌルランu
//			: ヌルランv
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainbowDecoder::DecodeMcuBlock(
	RPIC::DctMcuBlock **dctBlockOut, s32 frame, u8 *addr, u8 NRy, u8 NRu, u8 NRv)
{
	//printf("KR_HEAD: addr:%p, %02x %02x %02x %02x\n",
	//	addr, addr[0], addr[1], addr[2], addr[3]);

	struct KR_HEAD {
		u8	marker;
		u8	type;
		u8	compressed_size_h;
		u8	compressed_size_l;
	} *kr_head = (KR_HEAD*)addr;
	s32 block_size = (s32)(kr_head->compressed_size_h << 8) | kr_head->compressed_size_l;
	s32 rest = block_size;
	//printf("total_block_size=%d\n", block_size);

	// 出力先 
	RPIC::DctMcu *mcuTable[16] = {0};
	s32 numMcus = 0;
	
	// ブロックヘッダをオフセット 
	addr += sizeof(KR_HEAD);

	// ヘッダチェック。DCTデータならデコードを試みる 
	if (kr_head->marker == 0xff) {
		
		// ブロックの先頭データ 
		if (kr_head->type == 0xff) {
			
			// 量子化テーブル 
			u8 *dest = mQt;
			for (s32 i = 0; i < 128; i++) {
				*dest = *addr;
				addr++;
				dest++;
			}
			rest -= 128;
		}

#if 0
		if (rest > 6) {
			printf("compressed data:\n");
			for (s32 i = 0; i < rest; i++) {
				printf("%02x ", addr[i]);
				if ((i+1) % 16 == 0) printf("\n");
			}
			printf("\n");
		}
#endif
		
		// デコード 
		RPIC::BitReader *br = new RPIC::BitReader(addr, rest);
		u8 qc = 0;
		{
			s32 dc_yuv[3] = {0};
			u32 img_block[64 * 4] = {0};
			u8 corr_yuv[3] = {0x80, 0x80, 0x80};

			// KRブロック終端までやる 
			while (numMcus < 16) {
				//printf("mcu[%d] --- \n", numMcus);

				// デコーダーをここで 
				// NRLは0x80,0x00,0x00（=黒（ビット反転））に設定する 
				s32 dct_result[6 * 64] = {0};
				RPIC::HuffmanDecoder huff = RPIC::HuffmanDecoder(
#if 0
					0x80,	// NRLy
					0x00,	// NRLu
					0x00,	// NRLv
#else
					NRy,
					NRu,
					NRv,
#endif
					qc,
					mQt);
				s32 result = huff.decompress(dct_result, dc_yuv, br);

				// 成功 
				// NRLが存在した場合はMCUの個数が入っている   
				if (result >= 0) {

					// yuv補正値 
					corr_yuv[0] = huff.correctY();
					corr_yuv[1] = huff.correctU();
					corr_yuv[2] = huff.correctV();
	
					// 量子化係数を取り出しておく 
					qc = huff.qc();

					// 書き出し 
					if (result == 0) {

						// 復号後の値を保存。補正値も一緒に保存しておく 
						mRRam->writeMcu(numMcus, dct_result);
						mcuTable[numMcus++] = new RPIC::DctMcu(dct_result, corr_yuv);
						//printf("mcu[%d]=%p\n", numMcus-1, mcuTable[numMcus-1]);

					}
					else {

						//printf("NRL=%d, numMcus=%d\n", result, numMcus);

						// NRLのときは、出力するdctは0
						memset(dct_result, 0, sizeof(s32)*6*64);

						// 書き出し 
						for (s32 i = 0; (i < result) && (numMcus < 16); i++) {
							mRRam->writeMcu(numMcus, dct_result);
							//mRRam->dump(numMcus);
							mcuTable[numMcus++] = new RPIC::DctMcu(dct_result, corr_yuv);
							//printf("mcu[%d]=%p: NRL\n", numMcus-1, mcuTable[numMcus-1]);
						}

						// DCリセット 
						dc_yuv[0] = 0;
						dc_yuv[1] = 0;
						dc_yuv[2] = 0;
					}
				} 
				else if (result == -2) {

					// ビット枯渇 
					mRRam->readMcu(numMcus, dct_result);
					mcuTable[numMcus++] = new RPIC::DctMcu(dct_result, corr_yuv);
				}
				else {
	
					// 失敗したの破棄 
					for (s32 i = 0; i < numMcus; i++) {
						delete mcuTable[i];
					}
					if (frame >= 0) {
						fprintf(stderr, "%d:", frame+1);
					}
					fprintf(stderr, "huffman decode error.\n");
					return (-1);
				}
				/*
				printf("numMcus=%d\n", numMcus);
				printf("dc_yuv=%d,%d,%d, dc:%d,%d,%d,%d,%d,%d\n",
					dc_yuv[0], dc_yuv[1], dc_yuv[2],
					dct_result[0 * 64],
					dct_result[1 * 64],
					dct_result[2 * 64],
					dct_result[3 * 64],
					dct_result[4 * 64],
					dct_result[5 * 64]);
				*/
			}
			mRRam->swap();
			mRRam->clearBack();
		}
		u32 bit_pos  = br->bitPosition();
		u32 num_bits = br->numBits();
		//printf("[BLOCK END] block_size=%d bitpos=%d/%d\n", rest, bit_pos, num_bits);

		delete br;

		// ブロックを生成する 
		// 内部でアドレスを16個コピーしている 
		*dctBlockOut = new RPIC::DctMcuBlock(mcuTable);

		// ヘッダ＋ブロックサイズ＋ターミネーションブロック 
		return (sizeof(KR_HEAD) + block_size + 6);
	}

	// エラー 
	if (frame >= 0) {
		fprintf(stderr, "%d:", frame+1);
	}
	fprintf(stderr, "invalid block file marker: %x, %x\n", kr_head->marker, kr_head->type);
	return (-1);
}

