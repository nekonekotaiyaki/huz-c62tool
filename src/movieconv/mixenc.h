//--------------------------------------------------------------------------------------------------
// File		: mixenc.h
// Desc		: MIXファイルのエンコーダー 
//--------------------------------------------------------------------------------------------------
#ifndef	__MIX_ENCODER_H__
#define	__MIX_ENCODER_H__

#include "common.h"
#include <vector>
#include <string>

class MixEncoder {
public:
	MixEncoder(const char *app, const char *version);
	virtual ~MixEncoder();
	s32 mixAndOutput(
		const char *mixfile,
		const char *rmpvfile,
		const char *adpLfile,
		const char *adpRfile,
		bool useLine262);
private:
	s32 EncodeAndOutput(
		const char *filename,
		u8 *rmpv,
		u8 *adpL,
		u8 *adpR,
		u8 type,
		u8 adp_flags,
		u32 adp_data_size);
	s32 ReadRmpv(
		const char *file,
		u8 **rmpv,
		u8 *type);
	s32 ReadAdpMono(
		const char *file,
		u32 *data_size,
		u8 **adp,
		u8 *adp_type);
	s32 ReadAdpStereo(
		const char *fileL,
		const char *fileR,
		u32 *data_size,
		u8 **adpL,
		u8 **adpR,
		u8 *adp_type);
	u8 *ReadAdp(const char *file, u32 *data_size, u16 *sample_rate);
	u8 ConvertAdpType(u16 sample_rate);
	u32 GetSampleRate(u8 adp_type);
	void AppendAdp(std::vector<u8> *buff, const u8 *adp, u32 adp_size, u32 ofs, u32 size);

	// バッファ書き込み 
	void WriteData(std::vector<u8> &buff, const u8 *data, u32 size);

	std::string	mLabel;
};

#endif	// __MIX_ENCODER_H__
