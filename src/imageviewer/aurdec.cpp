//--------------------------------------------------------------------------------------------------
// File		: aurdec.cpp
// Desc		: HuC6273用イメージデコーダ 
//--------------------------------------------------------------------------------------------------
#include "aurdec.h"
#include "c62img.h"
#include <stdio.h>

//--------------------------------------------------------------------------------------------------
// AuroraDecoder
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AuroraDecoder::AuroraDecoder()
{
	// DirectXを初期化 
	mICColor = new APIC::ICColor();
	mICColor->init();

	// カラーモードをインデックスにしておく 
	mColorMode = APIC_CMODE_INDEX;

	// 色は0クリア 
	memset(mClut, 0, sizeof(u16)*512);
}
//--------------------------------------------------------------------------------------------------
// ~AuroraDecoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AuroraDecoder::~AuroraDecoder()
{
	if (mICColor) {
		delete mICColor;
	}
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: デコードしてビットマップにする 
// Param	: イメージファイル  
//			: CLUTファイル 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AuroraDecoder::exec(u8 *image, u8 *clut)
{
	// 初期化失敗してない？ 
	if (!mICColor->isInitialized()) {
		fprintf(stderr, "Device and Context is not initailized.\n");
		return (-1);
	}


	// カラーパレットは必須 
	if (!clut) {
		fprintf(stderr, "Clut is not null. Aurora image require clut.\n");
		return (-1);
	}

	C62IMAGEHEADER *imgHeader = (C62IMAGEHEADER*)image;
	C62IMAGEHEADER *clutHeader = (C62IMAGEHEADER*)clut;
	u8 *imageTop = image + sizeof(C62IMAGEHEADER);
	u8 *clutTop = clut + sizeof(C62IMAGEHEADER);

	// カラーパレットのフォーマットは9bitじゃなくてはいけない 
	if ((clutHeader->bpp != 9) || (clutHeader->size != 1024)) {
		fprintf(stderr, "Clut bpp must be 9bit.\n");
		return (-1);
	}

	// カラーモード 
	mColorMode = imgHeader->parameter[0];
	
	// イメージ情報 
	mWidth = imgHeader->width;
	mHeight = imgHeader->height;
	mPitch = imgHeader->width * sizeof(u16);
	mData = new u8[mPitch * mHeight];

	// イメージ展開 
	{
		// パケットはデコードする 
		if (imgHeader->type == C62IMG_TYPE_APPK) {
	
			struct PARAMETER {
				u8	colorMode;
				u8	numBlocks;
				u16	padding;
				u32	size;
			} *parameter = (PARAMETER*)&imgHeader->parameter[0];
	
			// パケット展開 
			u8 *p = imageTop;
			u8 *end = imageTop + parameter->size;
			while (p < end) {
	
				// パケットヘッダ 
				u16 header = *(u16*)p;
				u8 length = header & 0xff;
				p += sizeof(u16);
	
				// rect
				u16 left = *(u16*)p; p += sizeof(u16);
				u16 top = *(u16*)p; p += sizeof(u16);
				u16 right = *(u16*)p; p += sizeof(u16);
				u16 bottom = *(u16*)p; p += sizeof(u16);
	
				// コピー 
				u16 lineWidth = right - left + 1;
				u16 lineBytes = lineWidth * sizeof(u16);
				u32 offset = top * mPitch + left * sizeof(u16);
				u16 *dest = (u16*)(mData + offset);
				memcpy(dest, p, lineBytes);
				p += lineBytes;
			}
		}
		else {
			u8 size_0 = imgHeader->parameter[1];
			u8 size_8 = imgHeader->parameter[2];
			u8 size_16 = imgHeader->parameter[3];
			u32 size = (size_16 << 16) | (size_8 << 8) | size_0;
			memcpy(mData, imageTop, size);
		}
	}

	// Clutをコピー 
	memcpy(mClut, clutTop, sizeof(u16)*512);	
	return (0);
}

