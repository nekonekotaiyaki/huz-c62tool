//--------------------------------------------------------------------------------------------------
// File		: rpic_exporter.cpp
// Desc		: rainbow picture エクスポーター 
//--------------------------------------------------------------------------------------------------
#include "rpic_exporter.h"
#include "c62img.h"
#include <stdio.h>
#include <string.h>
#include <string>

// BitWriterのバッファサイズ 
#define	BIT_BUFFER_SIZE		(64 * 1024)

namespace RPIC {

//--------------------------------------------------------------------------------------------------
// Exporter
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Exporter::Exporter()
{
}
//--------------------------------------------------------------------------------------------------
// ~Exporter
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Exporter::~Exporter()
{
	ClearBlockTable();
}
//--------------------------------------------------------------------------------------------------
// exportDCT
// Desc		: DCTイメージの出力 
// Param	: イメージ幅 
//			: イメージ高さ 
//			: NRLカラー 
//			: 出力ファイル 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Exporter::exportDCT(u32 w, u32 h, u32 nrlColor, const char *outputfile)
{
	// データサイズ 
	u16 data_size = 0;
	for (s32 i = 0; i < (s32)mBlockTable.size(); i++) {
		BitWriter *blockData = ((DCTBlock*)mBlockTable[i])->data();
		data_size += blockData->size();
	}

	// ファイルヘッダ 
	C62IMAGEHEADER header = {
		C62IMG_TYPE_RPIC,
		24,
		data_size,
		(u16)w,
		(u16)h,
		{
			(u8)mBlockTable.size(),
			(u8)((nrlColor & 0x0000ff) >> 0),
			(u8)((nrlColor & 0x00ff00) >> 8),
			(u8)((nrlColor & 0xff0000) >> 16),
		}
	};

	// 書き出し 
	std::string filename = std::string(outputfile) + ".rpic";
	FILE *fp = fopen(filename.c_str(), "wb");
	if (fp) {
		fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
		for (s32 i = 0; i < (s32)mBlockTable.size(); i++) {
			BitWriter *blockData = ((DCTBlock*)mBlockTable[i])->data();
			fwrite(blockData->addr(), blockData->size(), 1, fp);
		}
		fclose(fp);
		return (0);
	}

	fprintf(stderr, "cannot open file.: %s\n", filename.c_str());
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// exportRLE
// Desc		: RLEイメージの出力 
// Param	: イメージ幅 
//			: イメージ高さ 
//			: 出力ファイル 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Exporter::exportRLE(u32 w, u32 h, const char *outputfile)
{
	// データサイズ 
	u16 data_size = 0;
	u8 numBits = 0;
	for (s32 i = 0; i < (s32)mBlockTable.size(); i++) {
		data_size += ((RLEBlock*)mBlockTable[i])->size();
		if (numBits == 0) {
			numBits = ((RLEBlock*)mBlockTable[i])->numBits();
		}
	}

	// ファイルヘッダ 
	C62IMAGEHEADER header = {
		C62IMG_TYPE_RPIC,
		numBits,
		data_size,
		(u16)w,
		(u16)h,
		{
			(u8)mBlockTable.size()
		}
	};

	// 書き出し 
	std::string filename = std::string(outputfile) + ".rpic";
	FILE *fp = fopen(filename.c_str(), "wb");
	if (fp) {
		fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);
		for (s32 i = 0; i < (s32)mBlockTable.size(); i++) {
			RLEBlock *block = (RLEBlock*)mBlockTable[i];
			fwrite(block->data(), block->size(), 1, fp);
		}
		fclose(fp);
		return (0);
	}

	fprintf(stderr, "cannot open file.: %s\n", filename.c_str());
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// ClearBlockTable
// Desc		: ブロックデータをクリア 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Exporter::ClearBlockTable()
{
	for (s32 i = 0; i < (s32)mBlockTable.size(); i++) {
		delete mBlockTable[i];
	}
	mBlockTable.clear();
}


//--------------------------------------------------------------------------------------------------
// Dctブロック 
//--------------------------------------------------------------------------------------------------
// DCTBlock
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Exporter::DCTBlock::DCTBlock()
{
	mHuffmanData = new BitWriter(BIT_BUFFER_SIZE);
	mBlockData = new BitWriter(BIT_BUFFER_SIZE * 16);
}
//--------------------------------------------------------------------------------------------------
// ~DCTBlock
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Exporter::DCTBlock::~DCTBlock()
{
	delete mHuffmanData;
	delete mBlockData;
}
//--------------------------------------------------------------------------------------------------
// buildData
// Desc		: ブロックデータを生成する 
// Param	: 逆量子化テーブルが含まれるか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Exporter::DCTBlock::buildData(bool hasQt)
{
	// 上位8bitはJPEGのマーカーの0xFFを指す 
	// 下位8bitが0xFFのときは逆量子化テーブル付き 
	// 下位8bitが0xF8はイメージの開始。0xF0-0xF3まではRLEで使用される 
	u16 kr_head = (0xff00) | (hasQt ? 0xff : 0xf8);

	// ブロックサイズを求める 
	// マーカーも考慮 
	u16 data_size = 0;
	u16 aligned_size = 0;
	for (s32 i = 0; i < (s32)mHuffmanData->size(); i++) {
		u8 data = mHuffmanData->data(i);
		if (data == 0xff) {
			data_size++;	// 0xFFのあとは0x00が入るため1byte追加する 
		}
		data_size++;
	}

	// 2byteアライン 
	aligned_size = ALIGN(data_size, 2);

	// KRヘッダ  
	mBlockData->writeHalf(kr_head);
	mBlockData->writeHalf(aligned_size+2);	// ダミー領域2byteを含める 

	// 圧縮データ 
	// 0xffのあとは0x00
	for (s32 i = 0; i < (s32)mHuffmanData->size(); i++) {
		u8 data = mHuffmanData->data(i);
		mBlockData->writeByte(data);
		//printf("[%d]:%x\n", i, data);
		if (data == 0xff) {
			mBlockData->writeByte(0x00);
		}
	}
						
	// アライメント領域 0-2byte
	s32 tmp = (aligned_size - data_size);
	while (tmp-- > 0) {
		mBlockData->writeByte(0x00);
	}

	// ダミー2byte 
	mBlockData->writeHalf(0x0000);

	// ターミネーションブロック6byte
	for (s32 i = 0; i < 6; i++) {
		mBlockData->writeByte(0x00);
	}
}


//--------------------------------------------------------------------------------------------------
// RLEブロック 
//--------------------------------------------------------------------------------------------------
// RLEBlock
// Desc		: コンストラクタ 
// Param	: ピクセルのビット深度  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Exporter::RLEBlock::RLEBlock(s32 bpp)
{
	mBufferSize = 0;

	// type
	// 4bit=0xf0
	// 5bit=0xf1
	// 6bit=0xf2
	// 7bit=0xf3
	mType = (bpp - 4) | 0xf0;
}
//--------------------------------------------------------------------------------------------------
// ~RLEBlock
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Exporter::RLEBlock::~RLEBlock()
{
}
//--------------------------------------------------------------------------------------------------
// addLLine
// Desc		: ランレングス情報を符号化して追加する 
// Param	: 行番号（0-15） 
//			: ランレングスコード 
//			: コード数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Exporter::RLEBlock::addLine(s32 raster, u32 *codes, u32 num)
{
	// --- RLEフォーマット ---
	// ※パックモード 
	// bppが高いほど圧縮が効かない 
	//
	// 7bit:
	//   下位1bit: 連続数 
	//   上位7bit: パレット番号 
	// 6bit:
	//   下位2bit: 連続数 
	//   上位6bit: パレット番号 
	// 5bit:
	//   下位3bit: 連続数 
	//   上位5bit: パレット番号 
	// 4bit:
	//   下位4bit: 連続数 
	//   上位4bit: パレット番号 
	//
	// 
	// ※アンパックモード 
	//  上記フォーマットの連続数のビットに0を設定した場合、
	//  次の1byteが「連続数 - 1」となる。0xff（256）のとき、続くバイトは0x00 
	// 

	s32 bpp = numBits();
	const u8 codeMask = (1 << bpp) - 1;
	const u8 countLimit = (1 << (8 - bpp)) - 1;
	const u8 bppShift = (8 - bpp);

	// ラインあたりのコード数を取り出して最終データを作成 
	s32 test = 0;
	for (s32 i = 0; i < (s32)num; i++) {
		u16 code = (codes[i] & 0xffff0000) >> 16;
		u16 count = (codes[i] & 0x0000ffff) >> 0;
		u8 pack_data = ((code & codeMask) << bppShift) | (count & countLimit);

		// パック時の数より連続数が多いならアンパックで。
		// また、パックデータが0xffの場合は、HuC6271的にNGなので、
		// アンパックにする必要がある。  
		if ((count > countLimit) || (pack_data == 0xff)) {

			// 連続数を0に設定 
			mRasterBuffer[raster].push_back((u8)((code & codeMask) << bppShift));

			// 書くのは「連続数 - 1」。0xffの後ろには0 
			mRasterBuffer[raster].push_back((u8)(count - 1));
			if (count > 0xff) {
				mRasterBuffer[raster].push_back(0x00);
			}
		}
		else {
			
			// パックモード 
			mRasterBuffer[raster].push_back(pack_data);
		}
	}
	mBufferSize += mRasterBuffer[raster].size();
}
//--------------------------------------------------------------------------------------------------
// buildData
// Desc		: 最終的なブロックデータを生成する 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Exporter::RLEBlock::buildData()
{
	// 2byteアライメント 
	u32 aligned_size = ALIGN(mBufferSize, 2);

	// ダミー2byteと、ターミネーションブロック6byte。
	// KINGの先読みが次の転送の先頭で送られるため、DCTと同じく0を置く 
	aligned_size += 2 + 6;

	// バッファサイズ分確保 
	// ヘッダサイズをここで足し込む  
	mBuffer.resize(aligned_size + 4);

	// ブロックヘッダ。DCTと同じく、上位バイトから書く。
	// 実機で表示できたデータは「FF F3 00 B2」の並びで、サイズにはターミネーションブロックも含まれていた 
	u32 offset = 0;
	mBuffer[offset++] = 0xff;
	mBuffer[offset++] = (u8)mType;
	mBuffer[offset++] = (u8)(aligned_size >> 8);
	mBuffer[offset++] = (u8)aligned_size;

	// イメージデータコピー 
	for (s32 i = 0; i < 16; i++) {
		u32 size = mRasterBuffer[i].size();
		memcpy(mBuffer.data() + offset, mRasterBuffer[i].data(), size);
		offset += size;
	}
}

}	// RPIC

