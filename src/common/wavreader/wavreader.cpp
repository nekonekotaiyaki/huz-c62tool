//--------------------------------------------------------------------------------------------------
// File		: wavreader.cpp
// Desc		: wavリーダー 
//--------------------------------------------------------------------------------------------------
#include "wavreader.h"
#include "riffdefs.h"

//--------------------------------------------------------------------------------------------------
// WavReader
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
WavReader::WavReader()
{
	mFile = nullptr;
	mDataOffset = 0;
	mSize = 0;
	mSampleRate = 0;
	mFormat = WAV_FORMAT_UNKNOWN;
	mBytesPerSec = 0;
	mBlockAlign = 0;
}
//--------------------------------------------------------------------------------------------------
// ~WavReader
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
WavReader::~WavReader()
{
	close();
}
//--------------------------------------------------------------------------------------------------
// open
// Desc		: wavファイルをオープンする 
// Param	: ファイル名 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 WavReader::open(const char *filename)
{
	// 閉じておく 
	close();

	// 開く 
	mFile = fopen(filename, "rb");
	if (!mFile) {
		fprintf(stderr, "cannot fopen file.: %s\n", filename);
		return (-1);
	}

	// ヘッダ 
	u32 size;
	{
		struct FILEHEADER {
			u32	riff;
			u32	size;
			u32	wave;
		} fileHeader;
		if (fread(&fileHeader, sizeof(FILEHEADER), 1, mFile) != 1) {
			fprintf(stderr, "read error: %s\n", filename);
			return (-1);
		}
	
		// ファイルチェック 
		if ((fileHeader.riff != TAG_RIFF) || (fileHeader.wave != TAG_WAVE)) {
			fprintf(stderr, "format error: %s\n", filename);
			return (-1);
		}
		size = fileHeader.size;
	}

	// チャンク 
	{
		struct CHUNK {
			u32	name;
			u32	size;
		} chunk;

		struct FORMAT {
			u16	format;
			u16	channels;
			u32	sample_rate;;
			u32	bytes_per_sec;
			u16	block_align;
			u16	bits_per_samples;
		} format;

		// チャンクチェック 
		while (!feof(mFile)) {

			// チャンク 
			if (fread(&chunk, sizeof(CHUNK), 1, mFile) != 1) {
				fprintf(stderr, "read error: %s\n", filename);
				return (-1);
			}

			// パディング 
			if (chunk.size & 0x1) {
				if (fseek(mFile, 1, SEEK_CUR) != 0) {
					fprintf(stderr, "read error: %s\n", filename);
					return (-1);
				}
			}

			if (chunk.name == TAG_DATA) {
				mSize = chunk.size;
				mDataOffset = ftell(mFile);
				break;
			}
			else if (chunk.name == TAG_FMT) {
				if (chunk.size != sizeof(FORMAT)) {
					fprintf(stderr, "invalid fmt chunk: %s\n", filename);
					return (-1);
				}
				if (fread(&format, sizeof(FORMAT), 1, mFile) != 1) {
					fprintf(stderr, "read error: %s\n", filename);
					return (-1);
				}

				// PCM以外サポート外 
				if (format.format != RIFF_FORMAT_PCM) {
					fprintf(stderr, "illegal format: %s\n", filename);
					return (-1);
				}

				// 量子化ビットは8bitか16bit以外はエラー 
				if ((format.bits_per_samples != 8) && (format.bits_per_samples != 16)) {
					fprintf(stderr, "illegal bits per samples: %s", filename);
					return (-1);
				}

				// フォーマット 
				switch (format.channels) {
				case 1:
					mFormat = (format.bits_per_samples == 8)
							? WAV_FORMAT_MONO8
							: WAV_FORMAT_MONO16;
					break;
				case 2:
					mFormat = (format.bits_per_samples == 8)
							? WAV_FORMAT_STEREO8
							: WAV_FORMAT_STEREO16;
					break;
				default:
					fprintf(stderr, "illegal channel number: %s\n", filename);
					return (-1);
				}

				// その他 
				mSampleRate = format.sample_rate;
				mBlockAlign = format.block_align;
				mBytesPerSec = format.bytes_per_sec;
			}
			else {
				if (fseek(mFile, chunk.size, SEEK_CUR) != 0) {
					fprintf(stderr, "read error: %s\n", filename);
					return (-1);
				}
			}
		}

		// データが見つからない 
		if (mSize == 0) {
			fprintf(stderr, "not found data chunk: %s\n", filename);
			return (-1);
		}

		// フォーマットが取れてない？ 
		if (mFormat == WAV_FORMAT_UNKNOWN) {
			fprintf(stderr, "illegal wav format: %s\n", filename);
			return (-1);
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// close
// Desc		: wavファイルをクローズする 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 WavReader::close()
{
	if (mFile) {
		fclose(mFile);
		mFile = nullptr;
		return (0);
	}
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// read
// Desc		: pcmデータを読み込む 
// Param	: 読み出し先バッファへのポインタ  
//			: サイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 WavReader::read(void *out, u32 size)
{
	if (mFile) {
		if (size > mSize) {
			fprintf(stderr, "read size too long.\n");
			return (-1);
		}
		if (fread(out, size, 1, mFile) != 1) {
			fprintf(stderr, "read error\n");
			return (-1);
		}
		return (0);
	}
	fprintf(stderr, "not opened file.\n");
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// rewind
// Desc		: ファイル位置を先頭へ 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 WavReader::rewind()
{
	if (mFile) {
		return (fseek(mFile, mDataOffset, SEEK_SET));
	}
	fprintf(stderr, "not opened file.\n");
	return (-1);
}

