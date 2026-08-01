//--------------------------------------------------------------------------------------------------
// File		: rpic_huffdec.h
// Desc		: ハフマンデコーダー 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_HUFFMAN_DECODER_H__
#define	__RPIC_HUFFMAN_DECODER_H__

#include "common.h"
#include "huffman/huffman.h"
#include "rpic_bitreader.h"

namespace RPIC {

class HuffmanDecoder : public Huffman {
public:
	HuffmanDecoder(u8 nry, u8 nru, u8 nrv, u8 qc, u8 *qt);
	virtual ~HuffmanDecoder();

	s32 decompress(s32 *dct_out, s32 *dc_yuv, BitReader *br);

	inline u8 qc() {
		return (mQc);
	}
	inline u8 correctY() {
		return (mCorrYUV[0]);
	}
	inline u8 correctU() {
		return (mCorrYUV[1]);
	}
	inline u8 correctV() {
		return (mCorrYUV[2]);
	}

private:
	void MakeDctTable(BitReader *br, s32 *out, s32 dc, const u8 *invQ, const Huffman::ENTRY *huffman_table);
	s32 GetDCCoef(BitReader *br, s32 bit_count, const Huffman::ENTRY *huffman_table);
	s32 GetACCoef(BitReader *br, u8 *zr, const Huffman::ENTRY *huffman_table);
	s32 GetCoef(BitReader *br, s32 bit_count);
	u8 GetHuffmanCode(BitReader *br, s32 bit_count, const Huffman::ENTRY *huffman_table);
	s32 DecodeFrontBlock(BitReader *br);
	s32 GetNRL(BitReader *br);
	void UpdateInvQuantumTable(BitReader *br);
	void MakeScaledInvQt();


	u8	mNRYUV[3];
	u8	mCorrYUV[3];
	u8	mQc;
	u8	mQt[128];
	u8	mInvQt[128];
};
}	// RPIC

#endif	// __RPIC_HUFFMAN_DECODER_H__
