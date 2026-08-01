//--------------------------------------------------------------------------------------------------
// File		: rmpvecn.cpp
// Desc		: Rainbow Motion Picture Video エンコーダー 
//--------------------------------------------------------------------------------------------------
#include "rmpvenc.h"
#include "c62img.h"
#include <stdio.h>

// ファイルバッファサイズ（CDROMサイズ） 
#define	FILE_BUFF_SIZE		(640 * 1024 * 1024)		// 640MB


//--------------------------------------------------------------------------------------------------
// RmpvEncoder
// Desc		: コンストラクタ 
// Param	: 出力ファイル名 
//			: フレームレート 
//			: フレーム幅 
//			: フレーム高さ 
//			: ピクセル深度 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RmpvEncoder::RmpvEncoder(
	const char *filename,
	u8 frame_rate,
	u16 width,
	u16 height,
	u8 bpp)
{
	mOutputFile = std::string(filename);
	mFrameRate = frame_rate;
	mWidth = width;
	mHeight = height;
	mBpp = bpp;
	mBlockNum = height / 16;

	// ファイルバッファ 
	mFileBuff = new u8[FILE_BUFF_SIZE];
	mFileBuffPos = 0;
}
//--------------------------------------------------------------------------------------------------
// ~RmpvEncoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RmpvEncoder::~RmpvEncoder()
{
	// データ本体は保持していないので特に後始末は不要 
	delete[] mFileBuff;
}
//--------------------------------------------------------------------------------------------------
// addImage
// Desc		: イメージファイルを登録する 
//			: ヘッダ検証とサイズ取得のみ行い、データ本体は読まない 
// Param	: RPICファイル 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RmpvEncoder::addImage(const char *rpicfile)
{
	// RPICファイルを開く 
	FILE *fp = fopen(rpicfile, "rb");
	if (!fp) {
		fprintf(stderr, "cannot open rpic file: %s\n", rpicfile);
		return (-1);
	}

	// ヘッダを読んで検証 
	C62IMAGEHEADER header;
	if (fread(&header, sizeof(C62IMAGEHEADER), 1, fp) != 1) {
		fclose(fp);
		fprintf(stderr, "read error: %s\n", rpicfile);
		return (-1);
	}
	if (header.type != C62IMG_TYPE_RPIC) {
		fclose(fp);
		fprintf(stderr, "not rpic file format: %s\n", rpicfile);
		return (-1);
	}

	s32 rest = FILE_BUFF_SIZE - mFileBuffPos;
	s32 dataSize = header.size;

	// もう入らない 
	if (rest < dataSize) {
		fclose(fp);
		fprintf(stderr, "rmpv file buffer is overflow: %s\n", rpicfile);
		return (-1);
	}

	// 読み込み 
	u8 *pointer = mFileBuff + mFileBuffPos;
	if (fread(pointer, dataSize, 1, fp) != 1) {
		fclose(fp);
		fprintf(stderr, "cannot read file image: %s\n", rpicfile);
		return (-1);
	}

	// ファイル閉じる 
	fclose(fp);

	// 追加 
	mFrames.push_back((u32)dataSize);

	// 更新 
	mFileBuffPos += dataSize;

	return (0);
}
//--------------------------------------------------------------------------------------------------
// flush
// Desc		: ファイルを吐き出す 
//			: 登録済みの元rpicファイルを1つずつ直接開いてストリームコピーする 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RmpvEncoder::flush()
{
	// 最低限一秒はないとだめ 
	if ((s32)mFrames.size() < mFrameRate) {
		fprintf(stderr, "not enough frame count. rate=%d, files=%d\n",
			mFrameRate, (s32)mFrames.size());
		return (-1);
	}

	// 多すぎる 
	// 16bitまで 
	if (mFrames.size() > 0xffff) {
		fprintf(stderr, "too many frame count. %d\n", (s32)mFrames.size());
		return (-1);
	}

	// 時間 
	s32 duration = (s32)mFrames.size() / mFrameRate;
	s32 frame_count = duration * mFrameRate;

	// オフセットテーブル作成(サイズだけで計算できる。データ本体は持たない) 
	struct RMPV_OFFSET {
		u32	offset;
		u32	size;
	};
	std::vector<RMPV_OFFSET> offsetTable;
	offsetTable.reserve(frame_count);

	u32 dataTop = sizeof(C62IMAGEHEADER) + (sizeof(RMPV_OFFSET) * frame_count);
	u32 dataOffset = 0;
	u32 dataSize = 0;
	for (s32 i = 0; i < frame_count; i++) {
		RMPV_OFFSET data = {
			dataTop + dataOffset,
			mFrames[i],
		};
		offsetTable.push_back(data);
		dataOffset += data.size;
		dataSize += data.size;
	}

	// ファイルヘッダ 
	struct RMPV_PARAM {
		u8	kr_block_num;
		u8	frame_rate;
		u16	frame_count;
		u32	data_size;
	};
	C62IMAGEHEADER header = {
		C62IMG_TYPE_RMPV,
		mBpp,
		0,
		mWidth,
		mHeight,
		{0}
	};
	RMPV_PARAM *param = (RMPV_PARAM*)&header.parameter[0];
	param->kr_block_num = mBlockNum;
	param->frame_rate = mFrameRate;
	param->frame_count = (u16)frame_count;
	param->data_size = dataSize;

	// 出力ファイルを開く 
	FILE *fp = fopen(mOutputFile.c_str(), "wb");
	if (!fp) {
		fprintf(stderr, "faild to write file: %s\n", mOutputFile.c_str());
		return (-1);
	}

	// ヘッダの書き出し  
	fwrite(&header, sizeof(C62IMAGEHEADER), 1, fp);

	// オフセットテーブル書き出し  
	fwrite(offsetTable.data(), sizeof(RMPV_OFFSET), frame_count, fp);

	// イメージ書き出し 
	fwrite(mFileBuff, mFileBuffPos, 1, fp);

	// 閉じる 
	fclose(fp);
	return (0);
}
