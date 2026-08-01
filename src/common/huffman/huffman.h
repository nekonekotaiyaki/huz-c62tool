//---------------------------------------------------------------------------------------------------
// File		: huffman.h
// Desc		: ハフマン基底クラス  
//---------------------------------------------------------------------------------------------------
#ifndef	__HUFFMAN_H__
#define	__HUFFMAN_H__

#include "common.h"

class Huffman {
public:
	struct ENTRY {
		u16	code;
		u16	len;
	};

	Huffman();
	virtual ~Huffman();

protected:
	void SetupEncodeTable();
	void SetupDecodeTable();
	u32 GetNumOfBits(s32 decimal);
	s32 ZigzagScan(s32 index);

	ENTRY	*mDcyTable;
	ENTRY	*mDccTable;
	ENTRY	*mAcyTable;
	ENTRY	*mAccTable;
};

#endif	// __HUFFMAN_H__
