//---------------------------------------------------------------------------------------------------
// File		: rpic_huffenc.h
// Desc		: ハフマン符号化 
//---------------------------------------------------------------------------------------------------
#ifndef	__RPIC_HUFFMAN_ENCODER_H__
#define	__RPIC_HUFFMAN_ENCODER_H__

#include "common.h"
#include "huffman/huffman.h"
#include "rpic_bitwriter.h"

namespace RPIC {

class HuffmanEncoder : public Huffman {
public:
	HuffmanEncoder(BitWriter *bitWriter);
	virtual ~HuffmanEncoder();
	void writeNRL(s32 skipCount);
	void writeQuantumTable(u8 *qt);
	void writeQuantumCoef(u8 coef);
	void compress(s32 *y1, s32 *y2, s32 *y3, s32 *y4, s32 *u, s32 *v);
	void compress2(s32 *y1, s32 *y2, s32 *y3, s32 *y4, s32 *u, s32 *v);
	void terminate();

private:
	void GetHuffmanCode_nr(s32 *code, s32 *len);
	void GetHuffmanCode_quantum(s32 *code, s32 *len, s32 coef);
	void GetHuffmanCode_dc(s32 *code, s32 *len, u8 dcbits, s32 dc, const ENTRY *dcTable);
	void GetHuffmanCode_ac(s32 *code, s32 *len, u8 acBits, s32 ac, s32 zr, const ENTRY *acTable);
	void WriteDc(s32 *dest, s32 *prev, const ENTRY *dcTable);
	void WriteAc(s32 *dest, const ENTRY *acTable);

	BitWriter	*mWriter;
	s32		mPrevDc[3];
};

}	// RPIC

#endif	// __RPIC_HUFFMAN_ENCODER_H__
