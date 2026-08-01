//--------------------------------------------------------------------------------------------------
// File		: rpic_dct.h
// Desc		: rainbow picture DCT
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_DCT_H__
#define	__RPIC_DCT_H__

#include "common.h"
#include "compute/compute.h"
#include "rpic_mcu.h"

namespace RPIC {

class Dct : public Compute {
public:
	Dct(u8 qc);
	virtual ~Dct();
	virtual s32 init() override;
	virtual s32 shutdown() override;
	s32 exec(McuBlock *blocks[], u32 num);
	void quantize(s32 *dctResult, float gamma);

	inline u8 qtcoef() {
		return (mQtCoef);
	}
	inline u8 *qtsource() {
		return (mQtSource);
	}
	inline float *qt() {
		return (mQtScaled);
	}
	inline bool isUseAutoQc() {
		return (mIsUseAutoQc);
	}

private:
	void MakeScaledQt(u8 qc);

	// コサインテーブル 
	float	mCos[64];

	// 量子化テーブル 
	// y=0-63,c=64-127
	bool	mIsUseAutoQc;
	float	mQtScaled[128];
	float	mQtDummy[128];
	u8		mQtSource[128];
	u8		mQtCoef;
};

}	// RPIC

#endif	// __RPIC_DCT_H__
