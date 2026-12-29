//--------------------------------------------------------------------------------------------------
// File		: rmpvecn.h
// Desc		: Rainbow Motion Picture Video エンコーダー 
//--------------------------------------------------------------------------------------------------
#ifndef	__RMPV_ENCODER_H__
#define	__RMPV_ENCODER_H__

#include "common.h"
#include <stdio.h>
#include <string>
#include <vector>

// flush()の進捗通知コールバック。currentは0-based、totalは対象フレーム数(端数切り捨て後)。 
typedef void (*RmpvProgressCallback)(s32 current, s32 total);

class RmpvEncoder {
public:
	RmpvEncoder(
		const char *filename,
		u8 frame_rate,
		u16 width,
		u16 height,
		u8 bpp);
	virtual ~RmpvEncoder();

	s32 addImage(const char *rpicfile);
	s32 flush();

private:
	// フレームの、ファイルバッファ内の位置 
	struct FRAME {
		u32	offset;
		u32	size;
	};

	s32 FindFrame(const u8 *data, u32 size);

	std::string	mOutputFile;
	std::vector<FRAME> mFrames;
	u8	*mFileBuff;
	u32	mFileBuffPos;
	u8	mFrameRate;
	u8	mBlockNum;
	u16	mWidth;
	u16	mHeight;
	u8	mBpp;
};


#endif	// __RMPV_ENCODER_H__
