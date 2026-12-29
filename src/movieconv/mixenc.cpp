//--------------------------------------------------------------------------------------------------
// File		: mixenc.cpp
// Desc		: MIXファイルのエンコーダー 
//--------------------------------------------------------------------------------------------------
#include "mixenc.h"
#include "c62img.h"
#include <stdio.h>
#include <string.h>

// MIX 
#define	MIX_TAG						(0x0058494d)
#define	MIX_SECTOR_SIZE				(0x800)

// ADPCMサンプリングレートタイプ 
#define	MIX_ADP_SAMPLE_RATE_4kHz	(0x1)
#define	MIX_ADP_SAMPLE_RATE_8kHz	(0x2)
#define	MIX_ADP_SAMPLE_RATE_16kHz	(0x3)
#define	MIX_ADP_SAMPLE_RATE_32kHz	(0x4)

// ライン数 
#define	MIX_ADP_LINE_263			(0 << 6)
#define	MIX_ADP_LINE_262			(1 << 6)


// スレレオかどうか 
#define	MIX_ADP_CHANNEL_MONO		(0 << 7)
#define	MIX_ADP_CHANNEL_STEREO		(1 << 7)

// MIXタイプ 
#define	MIX_TYPE_DCT				(0)
#define	MIX_TYPE_RLE				(1)

// フレームデータタイプ 
#define	MIX_NOP						(0)
#define	MIX_AdL						(1)
#define	MIX_AdR						(2)
#define	MIX_VID						(3)
#define	MIX_NUL						(4)
#define	MIX_EOF						(5)
#define	MIX_AnL						(6)
#define	MIX_AnR						(7)

// 構造体 
struct MIX_FILE_HEADER {
	u32	magic;
	s8	label[32];
	u8	type;
	u8	kr_block_num;
	u8	frame_rate;
	u8	adp_type;
	u32	header_sector;
	u32	data_sector;
	u32	file_size;
};

struct MIX_FRAME_HEADER {
	u16	size;
	u16	type;
};

//--------------------------------------------------------------------------------------------------
// MixEncoder
// Desc		: コンストラクタ 
// Param	: アプリ名  
//			: アプリバージョン 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
MixEncoder::MixEncoder(const char *app, const char *version)
{
	char label[32];
	strcpy(label, app);
	strcat(label, " ");
	strcat(label, version);
	mLabel = std::string(label);
}
//--------------------------------------------------------------------------------------------------
// ~MixEncoder
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
MixEncoder::~MixEncoder()
{
}
//--------------------------------------------------------------------------------------------------
// mixAndOutput
// Desc		: データを纏めて出力 
// Param	: 出力ファイル名  
//			: RMPVファイル名 
//			: ADP左ファイル名 
//			: ADP右ファイル名 
//			: ライン数が262かどうか 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 MixEncoder::mixAndOutput(
	const char *mixfile,
	const char *rmpvfile,
	const char *adpLfile,
	const char *adpRfile,
	bool useLine262)
{
	u32 adp_data_size = 0;
	u8 type = 0;
	u8 adp_type = 0;
	u8 *rmpv = nullptr;
	u8 *adpL = nullptr;
	u8 *adpR = nullptr;
	s32 result;

	// ビデオデータを取得 
	result = ReadRmpv(
		rmpvfile,
		&rmpv,
		&type);
	if (result < 0) {
		return (-1);
	}

	// オーディオ 
	if (adpLfile != nullptr) {

		// 右がない場合はモノラル 
		if (adpRfile == nullptr) {
			result = ReadAdpMono(
				adpLfile,
				&adp_data_size,
				&adpL,
				&adp_type);
			adp_type |= MIX_ADP_CHANNEL_MONO;
		}
		else {
			result = ReadAdpStereo(
				adpLfile,
				adpRfile,
				&adp_data_size,
				&adpL,
				&adpR,
				&adp_type);
			adp_type |= MIX_ADP_CHANNEL_STEREO;
		}
		if (result < 0) {
			delete[] rmpv;
			return (-1);
		}

		// line262
		if (useLine262) {
			adp_type |= MIX_ADP_LINE_262;
		}
		else {
			adp_type |= MIX_ADP_LINE_263;
		}
	}

	// エンコード 
	result = EncodeAndOutput(
		mixfile,
		rmpv,
		adpL,
		adpR,
		type,
		adp_type,
		adp_data_size);
	
	// 破棄 
	if (rmpv) {
		delete[] rmpv;
	}
	if (adpL) {
		delete[] adpL;
	}
	if (adpR) {
		delete[] adpR;
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// ReadRmpv
// Desc		: RMPVファイルの読み込み 
// Param	: ファイル名 
//			: データポインタを受け取るのポインタ 
//			: MIX_TYPEを受け取るポインタ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 MixEncoder::ReadRmpv(
	const char *file,
	u8 **rmpv,
	u8 *type)
{
	// RMPVを開く 
	FILE *fp = fopen(file, "rb");
	if (!fp) {
		fprintf(stderr, "cannot open rmpv.:%s\n", file);
		return (-1);
	}

	// 読み込み 
	u8 *data = nullptr;
	u32 size;
	{
		// サイズ取得 
		fseek(fp, 0, SEEK_END);
		size = ftell(fp);
		fseek(fp, 0, SEEK_SET);

		// 読み込み 
		data = new u8[size];
		fread(data, size, 1, fp);

		// 閉じる 
		fclose(fp);
	}

	// ファイルチェック 
	C62IMAGEHEADER *header = (C62IMAGEHEADER*)data;
	if (header->type != C62IMG_TYPE_RMPV) {
		fprintf(stderr, "not rmpv format.\n");
		delete[] data;
		return (-1);
	}

	// MIXタイプ 
	*type = (header->bpp == 24) ? MIX_TYPE_DCT : MIX_TYPE_RLE;

	// 読み込んだデータ 
	*rmpv = data;

	// OK
	return (0);
}
//--------------------------------------------------------------------------------------------------
// ReadAdpMono
// Desc		: モノラルADPCMを読み出す 
// Param	: ファイル名 
//			: ADPCMサイズを受け取るポインタ 
//			: ADPCMの実データのポインタを受け取るポインタ 
//			: MIXのadpタイプを受け取るポインタ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 MixEncoder::ReadAdpMono(
	const char *file,
	u32 *data_size,
	u8 **adp,
	u8 *adp_type)
{
	// ADPをロード 
	u16 sample_rate;
	*adp = ReadAdp(file, data_size, &sample_rate);
	if (!(*adp)) {
		return (-1);
	}

	// adpのサンプリングレートタイプをもらう 
	*adp_type = ConvertAdpType(sample_rate);
	if (*adp_type == 0) {
		fprintf(stderr, "illegal adpcm sample rate.:%d\n", sample_rate);
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// ReadAdpStereo
// Desc		: ステレオADPCMを読み出す 
// Param	: 左のファイル名 
//			: 右のファイル名 
//			: ADPCMサイズを受け取るポインタ 
//			: ADPCMの左の実データのポインタを受け取るポインタ 
//			: ADPCMの右の実データのポインタを受け取るポインタ 
//			: MIXのadpタイプを受け取るポインタ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 MixEncoder::ReadAdpStereo(
	const char *fileL,
	const char *fileR,
	u32 *data_size,
	u8 **adpL,
	u8 **adpR,
	u8 *adp_type)
{
	s32 result;
	u16 sample_rate;

	// 左のADPをロード  
	*adpL = ReadAdp(fileL, data_size, &sample_rate);
	if (!(*adpL)) {
		return (-1);
	}

	// 右のADPをロード  
	*adpR = ReadAdp(fileR, nullptr, nullptr);
	if (!(*adpR)) {
		delete[] *adpL;
		return (-1);
	}

	// adpのサンプリングレートタイプをもらう 
	*adp_type = ConvertAdpType(sample_rate);
	if (*adp_type == 0) {
		fprintf(stderr, "illegal adpcm sample rate.:%d\n", sample_rate);
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// ReadAdp
// Desc		: ADPCMファイルを読み込む（実体）
// Param	: ファイル名 
//			: ADPCMのデータサイズを受け取るポインタ 
//			: サンプリングレートを受け取るポインタ 
// Return	: ADPCMの波形データ 
//--------------------------------------------------------------------------------------------------
u8 *MixEncoder::ReadAdp(const char *file, u32 *data_size, u16 *sample_rate)
{
	// ADPファイルを開く 
	FILE *fp = fopen(file, "rb");
	if (!fp) {
		fprintf(stderr, "cannot open adp.:%s\n", file);
		return (nullptr);
	}

	u8 *data;
	{
		// サイズ取得 
		u32 sz;
		fseek(fp, 0, SEEK_END);
		sz = ftell(fp);
		fseek(fp, 0, SEEK_SET);

		// 読み込み 
		data = new u8[sz];
		fread(data, sz, 1, fp);

		// 閉じる 
		fclose(fp);
	}
	u8 *p = data + 12;

	struct CHUNK {
		u8	name[4];
		u32 size;
	};
	struct FORMAT {
		u16	format;
		u16	channels;
		u32	sample_rate;;
		u32	bytes_per_sec;
		u16	block_align;
		u16	bits_per_samples;
	};
	CHUNK *fmtChunk = (CHUNK*)p; p += sizeof(CHUNK);
	FORMAT *format = (FORMAT*)p; p += fmtChunk->size;
	CHUNK *dataChunk = (CHUNK*)p; p += sizeof(CHUNK);

	// 設定 
	if (data_size) {
		*data_size = dataChunk->size;
	}
	if (sample_rate) {
		*sample_rate = (u16)format->sample_rate;
	}

	// ADPの生データだけコピー 
	u8 *adp = new u8[dataChunk->size];
	memcpy(adp, p, dataChunk->size);

	// ファイルデータを破棄 
	delete[] data;
	return (adp);
}
//--------------------------------------------------------------------------------------------------
// ConvertAdpType
// Desc		: MIXのadp_typeを取得する 
// Param	: サンプリングレート 
//			: チャンネル数 
// Return	: MIXのadpcm_flags
//--------------------------------------------------------------------------------------------------
u8 MixEncoder::ConvertAdpType(u16 sample_rate)
{
	// 各サンプリングレートごとに設定する 
	// サンプリングレートはこの値なので注意 
	if ((sample_rate == 31560) || (sample_rate == 31440)) {
		return (MIX_ADP_SAMPLE_RATE_32kHz);
	}
	else if ((sample_rate == 15780) || (sample_rate == 15720)) {
		return (MIX_ADP_SAMPLE_RATE_16kHz);
	}
	else if ((sample_rate == 7890) || (sample_rate == 7860)) {
		return (MIX_ADP_SAMPLE_RATE_8kHz);
	}
	else if ((sample_rate == 3945) || (sample_rate == 3930)) {
		return (MIX_ADP_SAMPLE_RATE_4kHz);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// GetSampleRate
// Desc		: MIXのadp_typeからサンプリングレートを求める 
// Param	: MIXのadp_type 
// Return	: サンプリングレート 
//--------------------------------------------------------------------------------------------------
u32 MixEncoder::GetSampleRate(u8 adp_type)
{
	u32 rate = (adp_type & MIX_ADP_LINE_262) ? 31440 : 31560;
	switch (adp_type & 0x7) {
	case MIX_ADP_SAMPLE_RATE_16kHz: return (rate / 2);
	case MIX_ADP_SAMPLE_RATE_8kHz:	return (rate / 4);
	case MIX_ADP_SAMPLE_RATE_4kHz:	return (rate / 8);
	}
	return (rate);
}
//--------------------------------------------------------------------------------------------------
// AppendAdp
// Desc		: ADPCMデータを追加する。データが足りないところは、無音で埋める 
// Param	: 追加先 
//			: ADPデータの先頭ポインタ 
//			: ADPデータのサイズ 
//			: 読み込み位置 
//			: 追加するサイズ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MixEncoder::AppendAdp(std::vector<u8> *buff, const u8 *adp, u32 adp_size, u32 ofs, u32 size)
{
	u32 rest = (ofs < adp_size) ? (adp_size - ofs) : 0;
	u32 copy = (size < rest) ? size : rest;
	if (copy > 0) {
		buff->insert(buff->end(), adp + ofs, adp + ofs + copy);
	}

	// 80H は +1、-1 の順。レベルを変えずに止まる 
	buff->insert(buff->end(), size - copy, 0x80);
}
//--------------------------------------------------------------------------------------------------
// EncodeAndOuutput
// Desc		: エンコードと出力を行う 
// Param	: 出力ファイル名 
//			: MIXファイルヘッダへのポインタ 
//			: RMPVデータの先頭ポインタ 
//			: ADPデータの先頭ポインタ（左） 
//			: ADPデータの先頭ポインタ（右） 
//			: MIXタイプ 
//			: ADPタイプ  
//			: ADPデータのサイズ（１チャンネルあたり） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 MixEncoder::EncodeAndOutput(
	const char *mixfile,
	u8 *rmpv,
	u8 *adpL,
	u8 *adpR,
	u8 type,
	u8 adp_type,
	u32 adp_data_size)
{
	// RMPV情報 
	struct RMPV_PARAM {
		u8	kr_block_num;
		u8	frame_rate;
		u16	frame_count;
		u32	data_size;
	} *rmpv_param = (RMPV_PARAM*)&((C62IMAGEHEADER*)rmpv)->parameter[0];

	struct RMPV_OFS {
		u32	offset;
		u32	size;
	} *rmpv_ofs = (RMPV_OFS*)(rmpv + sizeof(C62IMAGEHEADER));

	bool hasAdpcm = (adpL != nullptr);
	u8 channels = (adpL && adpR) ? 2 : 1;
	u32 adp_ofs = 0;	// 出力した音声のバイト数（１チャンネルあたり） 

	// フレームごとの音声の量は、音声の長さではなく、サンプリングレートとフレームレートで決める。
	// 少ないと、再生が読み込みを追い越して、リングバッファの古い音が鳴る 
	u32 adp_rate = GetSampleRate(adp_type);
	u32 adp_div = rmpv_param->frame_rate * 2;	// 1バイトに2サンプル 

	// データを取得 
	std::vector<MIX_FRAME_HEADER> mixHeads;
	std::vector<u8> mixData;
	MIX_FRAME_HEADER frame_head;
	for (s32 i = 0; i < (s32)rmpv_param->frame_count; i++) {

		// 動画の追加 
		{
			frame_head.type = MIX_VID;
			frame_head.size = rmpv_ofs->size;
			mixHeads.push_back(frame_head);

			// データを追加 
			mixData.insert(
				mixData.end(),
				rmpv + rmpv_ofs->offset,
				rmpv + rmpv_ofs->offset + rmpv_ofs->size);

			// 次へ 
			rmpv_ofs++;
		}

		// 音声 
		if (hasAdpcm) {

			// このフレームの終わりまでに必要な量。割り切れないぶんは、次のフレームに回す。
			// KRAMに読み込む単位が16bitなので、2バイトに切り上げる 
			u32 adp_end = ((u32)(i + 1) * adp_rate + adp_div - 1) / adp_div;
			adp_end = ALIGN(adp_end, 2);
			u32 adp_trans_size = adp_end - adp_ofs;

			// モノラルは左としてヘッダとデータを追加   
			frame_head.type = MIX_AdL;
			frame_head.size = adp_trans_size;
			mixHeads.push_back(frame_head);

			// データを追加 
			AppendAdp(&mixData, adpL, adp_data_size, adp_ofs, adp_trans_size);

			// ステレオの時 
			if (channels == 2) {

				// オーディオ右のヘッダとデータを追加   
				frame_head.type = MIX_AdR;
				frame_head.size = adp_trans_size;
				mixHeads.push_back(frame_head);

				// データを追加 
				AppendAdp(&mixData, adpR, adp_data_size, adp_ofs, adp_trans_size);
			}

			// 更新 
			adp_ofs += adp_trans_size;
		}
	}

	// 終端子 
	u32 mix_head_size = sizeof(MIX_FILE_HEADER);	// ファイルヘッダを含む！ 
	u32 mix_data_size = (u32)mixData.size();
	{
		// ADPCMの停止 
		if (hasAdpcm) {

			// モノラルは左としてヘッダを追加   
			frame_head.type = MIX_AnL;
			frame_head.size = 0;
			mixHeads.push_back(frame_head);

			// ステレオの時 
			if (channels == 2) {

				// オーディオ右のヘッダを追加   
				frame_head.type = MIX_AnR;
				frame_head.size = 0;
				mixHeads.push_back(frame_head);
			}
		}

		// NUL
		u32 a = ALIGN(mix_data_size, MIX_SECTOR_SIZE) - mix_data_size;
		if (a > 0) {
			frame_head.type = MIX_NUL;
			frame_head.size = a;
			mixHeads.push_back(frame_head);
		}

		// EOF
		frame_head.type = MIX_EOF;
		frame_head.size = 0;
		mixHeads.push_back(frame_head);

		// ここで確定する 
		mix_head_size += mixHeads.size() * sizeof(MIX_FRAME_HEADER);
	}

	// ファイルを書き出す 
	{
		// MIXヘッダ 
		// セクター単位でデータサイズは持っておく 
		MIX_FILE_HEADER header = {
			MIX_TAG,
			{0},
			type,
			rmpv_param->kr_block_num,
			rmpv_param->frame_rate,
			adp_type,
			ALIGN(mix_head_size, MIX_SECTOR_SIZE) / MIX_SECTOR_SIZE,
			ALIGN(mix_data_size, MIX_SECTOR_SIZE) / MIX_SECTOR_SIZE,
			0,
		};

		// ラベル 
		// 31文字すきなもの。とりま、ツール名とバージョン入れとく 
		strcpy(header.label, mLabel.c_str());

		// ファイルサイズ 
		// ストリーミングには使わないけど。。。 
		header.file_size += header.header_sector * MIX_SECTOR_SIZE;
		header.file_size += header.data_sector * MIX_SECTOR_SIZE;

		// 書き出し 	
		FILE *fp = fopen(mixfile, "wb");
		if (fp) {

			// ヘッダセグメントを書き出す 
			{
				// セクター単位のバッファ確保 
				u32 mix_head_sector_size = header.header_sector * MIX_SECTOR_SIZE;
				u8 *mix_head = new u8[mix_head_sector_size];
				u8 *head_p = mix_head;

				// 0クリア 
				memset(mix_head, 0, mix_head_sector_size);

				// ファイルヘッダのコピー 
				memcpy(head_p, &header, sizeof(MIX_FILE_HEADER));
				head_p += sizeof(MIX_FILE_HEADER);

				// フレームヘッダのコピー 
				memcpy(head_p, mixHeads.data(), mixHeads.size()*sizeof(MIX_FRAME_HEADER));

				// 書き込み 
				fwrite(mix_head, mix_head_sector_size, 1, fp);

				// 破棄 
				delete[] mix_head;
			}

			// データセグメントを書き出す 
			{
				// フレームデータのバッファを確保 
				u32 mix_data_sector_size = header.data_sector * MIX_SECTOR_SIZE;
				u8 *mix_data = new u8[mix_data_sector_size];

				// 0クリア 
				memset(mix_data, 0, mix_data_sector_size);

				// データコピー 
				memcpy(mix_data, mixData.data(), mix_data_size);

				// 書き込み 
				fwrite(mix_data, mix_data_sector_size, 1, fp);

				// 破棄 
				delete[] mix_data;
			}

			// 閉じる 
			fclose(fp);
		}
		else {
			fprintf(stderr, "failed to output mix.:%s\n", mixfile);
			return (-1);
		}
	}
	return (0);
}

