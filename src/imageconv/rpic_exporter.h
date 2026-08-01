//--------------------------------------------------------------------------------------------------
// File		: rpic_exporter.h
// Desc		: rainbow picture エクスポーター 
//--------------------------------------------------------------------------------------------------
#ifndef	__RPIC_EXPORTER_H__
#define	__RPIC_EXPORTER_H__

#include "common.h"
#include "rpic_bitwriter.h"
#include <vector>

namespace RPIC {

class Exporter {
public:

	// ブロック管理用基底クラス 
	class Block {
	public:
		Block() {};
		virtual ~Block() {}
	};

	// DCTブロック 
	class DCTBlock : public Block {
	public:
		DCTBlock();
		virtual ~DCTBlock();
		void buildData(bool hasQt);
		inline BitWriter *huffmanWriter() {
			return (mHuffmanData);
		}
		inline BitWriter *data() {
			return (mBlockData);
		}
	private:
		BitWriter	*mHuffmanData;
		BitWriter	*mBlockData;
	};

	// RLEブロック 
	class RLEBlock : public Block {
	public:
		RLEBlock(s32 bpp);
		virtual ~RLEBlock();
		void addLine(s32 raster, u32 *codes, u32 num);
		void buildData();
		inline u32 size() {
			return (mBuffer.size());
		}
		inline u8 *data() {
			return (mBuffer.data());
		}
		inline u8 numBits() {
			return ((mType & 0xf) + 4);
		}
	private:
		std::vector<u8>	mRasterBuffer[16];
		std::vector<u8>	mBuffer;
		u32	mBufferSize;
		u16	mType;
	};

	Exporter();
	virtual ~Exporter();
	s32 exportDCT(u32 w, u32 h, u32 nrlColor, const char *outputfile);
	s32 exportRLE(u32 w, u32 h, const char *outputfile);

	inline void addDCTBlock(DCTBlock *block) {
		mBlockTable.push_back(block);
	}
	inline void addRLEBlock(RLEBlock *block) {
		mBlockTable.push_back(block);
	}
	inline void reset() {
		ClearBlockTable();
	}

private:
	void ClearBlockTable();

	std::vector<Block*>	mBlockTable;
};


}	// RPIC

#endif	// __RPIC_EXPORTER_H__
