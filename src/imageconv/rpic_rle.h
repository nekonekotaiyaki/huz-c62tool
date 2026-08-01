//--------------------------------------------------------------------------------------------------
// File		: rpic_rle.h
// Desc		: ランレングスエンコード 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_RLE_H__
#define	__RPIC_RLE_H__

#include "common.h"
#include "image.h"
#include "rpic_exporter.h"
#include <vector>

namespace RPIC {

class RLE {
public:
	RLE();
	virtual ~RLE();
	Exporter::RLEBlock *encode(s32 index, Image *input, u32 clutBpp);

private:
	void CalcLineLength(std::vector<u32> &outBuff, u16 *src, u32 width);
	u16 Process(std::vector<u32> &outBuff, std::vector<u8> &buffer, u8 src, u16 c);

	std::vector<u32>	mCodeData;
};


}	// RPIC

#endif	// __RPIC_RLE_H__
