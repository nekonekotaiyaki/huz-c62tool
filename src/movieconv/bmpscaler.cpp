//--------------------------------------------------------------------------------------------------
// File		: bmpscaler.cpp
// Desc		: ビットマップスケーラー 
//--------------------------------------------------------------------------------------------------
#include "bmpscaler.h"
#include <stdio.h>
#include <string.h>

//--------------------------------------------------------------------------------------------------
// BitmapScaler
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
BitmapScaler::BitmapScaler()
{
}
//--------------------------------------------------------------------------------------------------
// ~BitmapScaler
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
BitmapScaler::~BitmapScaler()
{
}
//--------------------------------------------------------------------------------------------------
// scaleAndOutput
// Desc		: スケーリングしてビットマップ出力する 
// Param	: 出力ファイル名  
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 BitmapScaler::scaleAndOutput(const char *file)
{
	// 24bitのイメージのはず 
	u32 w, h, pitch;
	u16 bpp;
	u8 *img = nullptr;
	s32 result = ReadImage(file, &w, &h, &pitch, &bpp, &img, NULL);
	if ((bpp != 24) || (result < 0)) {
		if (bpp != 24) {
			fprintf(stderr, "bitmap pixel depth is not 24bit.\n");
		}
		return (-1);
	}

	// 現在の値 
	mWidth = w;
	mHeight = h;

	// 弄る必要はない 
	if ((w == 256) && ((h >= 16) && ((h % 16) == 0))) {
		delete[] img;
		return (0);
	}

	// 拡大率 
	float scale = 256.0f / (float)w;

	// 新しい幅と高さ 
	u32 target_w = 256;
	u32 target_h = ALIGN((u32)(h * scale), 16);

	// メモリ確保 
	u32 target_pitch = ALIGN(target_w * 3, 4);
	u32 target_size = target_h * target_pitch;
	u8 *target_buff = new u8[target_size];

	// メモリクリア 
	memset(target_buff, 0, target_size);

	// スケーリング（最近傍彭法） 
	float sx = (float)target_w / (float)w;
	float sy = (float)target_h / (float)h;

	// 出力 
	for (s32 y = 0; y < target_h; y++) {
		s32 src_index_y = (s32)(y / sy);

		// 念のためクランプ 
		if (src_index_y >= (s32)h) {
			src_index_y = h - 1;
		}

		// ライントップ 
		u8 *dest_line = target_buff + (y * target_pitch);
		u8 *src_line = img + (src_index_y * pitch);

		// コピー 
		for (s32 x = 0; x < (s32)target_w; x++) {
			s32 src_index_x = (s32)(x / sx);

			// 念のためクランプ 
			if (src_index_x >= (s32)w) {
				src_index_x = w - 1;
			}

			u8 *d = &dest_line[x * 3];
			u8 *s = &src_line[src_index_x * 3];
			memcpy(d, s, 3);
		}
	}

	// 元画像を破棄 
	delete[] img;

	// スケーリング後の情報を正とする 
	img = target_buff;
	w = target_w;
	h = target_h;
	pitch = target_pitch;

	// 最終的に書き出す 
	result = WriteImage(file, w, h, pitch, 24, img, NULL);
	delete[] img;

	mWidth = w;
	mHeight = h;
	return (result);
}
