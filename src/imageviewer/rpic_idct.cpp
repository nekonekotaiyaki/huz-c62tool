//--------------------------------------------------------------------------------------------------
// File		: rpic_idct.cpp
// Desc		: rainbow picture IDCT
//--------------------------------------------------------------------------------------------------
#include "rpic_idct.h"
#include "rpic_stage_idct.h"
#include "rpic_stage_pack.h"
#include <stdio.h>

namespace RPIC {


//--------------------------------------------------------------------------------------------------
// IDct
// Desc		: コンストラクタ 
// Param	: 描画をGPUで行うかどうか  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
IDct::IDct(bool renderWithGpu)
{
	mRenderWithGpu = renderWithGpu;
}
//--------------------------------------------------------------------------------------------------
// ~IDct
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
IDct::~IDct()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 IDct::init()
{
	s32 result = Compute::init();
	if (result < 0) {
		return (-1);
	}
	mInitialized = false;

	// ステージ生成 
	mStages.resize(2);
	mStages[0] = new IDctStage(mCtx, mUploadBuff, mReadbackBuff);
	mStages[1] = new PackStage(mCtx, mUploadBuff, mReadbackBuff);

	// ステージの初期化 
	for (s32 i = 0; i < 2; i++) {
		result = mStages[i]->init(mDev);
		if (result < 0) {
			return (-1);
		}
	}
	mInitialized = true;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 IDct::shutdown()
{
	for (s32 i = 0; i < 2; i++) {
		if (mStages[i]) {
			delete mStages[i];
		}
	}
	mStages.clear();
	Compute::shutdown();
	return (0);
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: 実行 
// Param	: 結果を受け取るポインタ 
//			: 入力テータ 
//			: 補正値テーブル 
//			: ブロック数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 IDct::exec(u32 *idct_out, float *dct_in, s32 *corr_yuv, u32 num)
{
	if (!mInitialized) {
		fprintf(stderr, "IDCT is not initialized.\n");
		return (-1);
	}

	IDctStage::PARAM idctParam = {
		dct_in,
		num
	};
	PackStage::PARAM packParam = {
		((IDctStage*)mStages[0])->outUAV(),
		corr_yuv,
		idct_out,
		num,
		mRenderWithGpu
	};
	s32 result;
	result = mStages[0]->exec((void*)&idctParam);
	if (result < 0) {
		fprintf(stderr, "CS: idct stage error\n");
		return (-1);
	}
	result = mStages[1]->exec((void*)&packParam);
	if (result < 0) {
		fprintf(stderr, "CS: pack stage error\n");
		return (-1);
	}
	return (0);
}

//--------------------------------------------------------------------------------------------------
// writeImage
// Desc		: RLEをデコードしたイメージバッファをUAVに書き込む 
// Param	: イメージバッファ 
//			: イメージサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 IDct::writeImage(u8 *imageBuffer, u32 size)
{
	s32 result = ((PackStage*)mStages[1])->writeImageToUAV(imageBuffer, size);
	return (result);
}

}	// RPIC

