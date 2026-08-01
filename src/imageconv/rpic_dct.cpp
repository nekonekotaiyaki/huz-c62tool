//--------------------------------------------------------------------------------------------------
// File		: rpic_dct.cpp
// Desc		: rainbow picture DCT
//--------------------------------------------------------------------------------------------------
#include "rpic_dct.h"
#include "rpic_stage_dct.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <chrono>
#include <algorithm>

namespace RPIC {

// 量子化テーブル 
static const u8	rainbow_qt_y[64] = {
	0x04, 0x03, 0x04, 0x05, 0x06, 0x06, 0x07, 0x07,
	0x03, 0x03, 0x04, 0x05, 0x06, 0x07, 0x07, 0x23,
	0x04, 0x04, 0x05, 0x05, 0x06, 0x07, 0x0b, 0x3b,
	0x04, 0x04, 0x05, 0x06, 0x07, 0x0b, 0x17, 0xfe,
	0x05, 0x05, 0x06, 0x07, 0x0b, 0x23, 0x43, 0xfe,
	0x05, 0x05, 0x06, 0x07, 0x1b, 0x37, 0xfe, 0xfe,
	0x06, 0x06, 0x07, 0x0b, 0x3b, 0x4b, 0xfe, 0xfe,
	0x07, 0x07, 0x0b, 0x3f, 0x77, 0xfe, 0xfe, 0xfe
};
static const u8	rainbow_qt_c[64] = {
	0x0c, 0x04, 0x05, 0x07, 0x13, 0x83, 0xfe, 0xfe,
	0x04, 0x04, 0x05, 0x07, 0x1b, 0xfe, 0xfe, 0xfe,
	0x04, 0x05, 0x07, 0x0b, 0x63, 0xfe, 0xfe, 0xfe,
	0x05, 0x06, 0x07, 0x13, 0x83, 0xfe, 0xfe, 0xfe,
	0x07, 0x07, 0x0b, 0x63, 0xfe, 0xfe, 0xfe, 0xfe,
	0x07, 0x0b, 0x43, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0x0b, 0x63, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe,
	0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe
};


//--------------------------------------------------------------------------------------------------
// Dct
// Desc		: コンストラクタ 
// Param	: 量子化係数（0-15）  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Dct::Dct(u8 qc)
{
	// DCT用コサインテーブル 
	const float PI = 3.14159265358f;
	for (s32 u = 0; u < 8; u++) {
		for (s32 x = 0; x < 8; x++) {
			mCos[u * 8 + x] = cosf((((2*x+1)*u*PI)/16.0f));
		}
	}

	// 保存しておく 
	memcpy(mQtSource + 0x00, rainbow_qt_y, 64);
	memcpy(mQtSource + 0x40, rainbow_qt_c, 64);

	// オートを使うかどうか 
	mIsUseAutoQc = !((qc >= 0) && (qc <= 15));

	// 生成する 
	if (!mIsUseAutoQc) {
		MakeScaledQt(qc);
	}

	// オートの時のダミーテーブル 
	// オートのときはシェーダーで量子化しない 
	for (s32 i = 0; i < 128; i++) {
		mQtDummy[i] = 1.0f;
	}
}
//--------------------------------------------------------------------------------------------------
// ~Dct
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Dct::~Dct()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: 量子化係数  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Dct::init()
{
	// 基底クラスの初期化を呼び出しD3D11を初期化 
	s32 result = Compute::init();
	if (result < 0) {
		return (-1);
	}

	// ステージ用に寝かす 
	mInitialized = false;

	// ステージ生成  
	float *qt = mIsUseAutoQc ? mQtDummy : mQtScaled;
	//printf("qt=%p, dummy=%p, scale=%p\n", qt, mQtDummy, mQtScaled);
	mStages.resize(1);
	mStages[0] = new DctStage(
		mCtx,
		mUploadBuff,
		mReadbackBuff,
		mCos,
		qt);

	// ステージの初期化 
	result = mStages[0]->init(mDev); 
	if (result < 0) {
		return (-1);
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
s32 Dct::shutdown()
{
	for (s32 i = 0; i < (s32)mStages.size(); i++) {
		if (mStages[i]) {
			delete mStages[i];
			mStages[i] = nullptr;
		}
	}
	mStages.clear();

	// 破棄 
	Compute::shutdown();
	return (0);
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: 実行 
// Param	: ブロックテーブル 
//			: ブロック数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Dct::exec(McuBlock *blocks[], u32 num)
{
	if (!mInitialized) {
		fprintf(stderr, "DCT is not initialized.\n");
		return (-1);
	}

	DctStage::PARAM param = {
		blocks,
		num
	};
	s32 result = mStages[0]->exec((void*)&param);
	if (result < 0) {
		fprintf(stderr, "CS: dct stage error\n");
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// quantize
// Desc		: 量子化を行う 
// Param	: 対象のDCT値（量子化後の書き込み先でもある）
//			: ガンマカーブパラメータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Dct::quantize(s32 *dctResult, float gamma)
{
	s32 activity = 0;
	for (s32 i = 0; i < 6; i++) {
		for (s32 j = 1; j < 64; j++) {
			activity += abs(dctResult[(i * 64) + j]);
		}
	}

	// 係数を求める 
	float normalized = (float)activity / 1500.0f;
	normalized = std::min(normalized, 1.0f);
	float curved = powf(normalized, gamma);
	u8 qc = std::clamp(15 - (s32)(curved * 15), 0, 15);

	//printf("activity=%d, ac=%d\n", activity, qc);

	// 更新する 
	MakeScaledQt(qc);

	// Y
	float *qt_y = &mQtScaled[0x00];
	for (s32 i = 0; i < 4; i++) {
		for (s32 j = 0; j < 64; j++) {
			s32 index = (i * 64) + j;
			float qt = qt_y[j];
			dctResult[index] = (s32)round((float)dctResult[index] / qt);
		}
	}

	// UV
	float *qt_c = &mQtScaled[0x40];
	for (s32 i = 4; i < 6; i++) {
		for (s32 j = 0; j < 64; j++) {
			s32 index = (i * 64) + j;
			float qt = qt_c[j];
			dctResult[index] = (s32)round((float)dctResult[index] / qt);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// MakeScaledQt
// Desc		: 量子化テーブル生成 
// Param	: 量子化係数（0-15）  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Dct::MakeScaledQt(u8 qc)
{
	u8 *qt_y = &mQtSource[0x00];
	u8 *qt_c = &mQtSource[0x40];

	// Qcを更新する 
	mQtCoef = qc;

	// 量子化テーブル 
	// 4で割る 
	
	// Y
	for (s32 i = 0; i < 64; i++) {
		s32 val = (mQtCoef == 0) ? 1 : ((qt_y[i] * mQtCoef) >> 2);
		if (val < 1) {
			val = 1;
		}
		else if (val > 0xfe) {
			val = 0xfe;
		}
		mQtScaled[0x00 + i] = (float)val;
	}

	// C
	for (s32 i = 0; i < 64; i++) {
		s32 val = (qt_c[i] * ((i == 0) ? 1 : mQtCoef)) >> 2;
		if (val < 1) {
			val = 1;
		}
		else if (val > 0xfe) {
			val = 0xfe;
		}
		mQtScaled[0x40 + i] = (float)val;
	}
}
}	// RPIC

