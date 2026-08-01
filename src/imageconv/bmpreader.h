//--------------------------------------------------------------------------------------------------
// File		: bmpreader.h
// Desc		: ビットマップリーダー 
//--------------------------------------------------------------------------------------------------
#ifndef	__BMP_READER_H__
#define	__BMP_READER_H__

#include "common.h"
#include "image.h"
#include "clut.h"

class BitmapReader {
public:
	BitmapReader();
	virtual ~BitmapReader();
	s32 fromFile(const char *filename, Image **image, Clut **clut);
};

#endif	// __BMP_READER_H__
