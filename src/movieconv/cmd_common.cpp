//--------------------------------------------------------------------------------------------------
// File		: cmd_common.cpp
// Desc		: コマンド処理共通 
//--------------------------------------------------------------------------------------------------
#include "cmd_common.h"
#include "c62img.h"
#include "mediautility.h"
#include "wavreader/wavreader.h"
#include "bmpscaler.h"
#include "rmpvenc.h"
#include <stdio.h>
#include <vector>
#include <string>

//--------------------------------------------------------------------------------------------------
// RmpvFlushProgressCallback
// Desc		: RmpvEncoder::flush()の進捗通知コールバック 
// Param	: 現在のフレーム番号(0-based) 
//			: 対象フレーム数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void RmpvFlushProgressCallback(s32 current, s32 total)
{
	// 出力頻度を間引く(毎フレームだとI/Oのボトルネックになりかねないため) 
	if (((current % 16) == 0) || (current == total - 1)) {
		float p = (float)(current + 1) / total * 100.0f;
		fprintf(stdout, "\routput RMPV...%d%%\x1b[K", (s32)p);
		fflush(stdout);
	}
}

//--------------------------------------------------------------------------------------------------
// RmpvProcessCallback
// Desc		: Rmpvコンバートの終了をフックするコールバック 
// Param	: コールバックパラメータ 
// Return	: 真偽  
//--------------------------------------------------------------------------------------------------
static bool RmpvProcessCallback(void *param)
{
	MediaUtility nul = MediaUtility("nul");
	std::vector<std::string> files;
	s32 numFiles = *(s32*)param;

	if (!nul.findFiles(files, "frames", "*.rpic")) {

		// まだ1枚もない（パレットを作っている間など） 
		fprintf(stdout, "\rconvert to RPIC...0%%\x1b[K");
		fflush(stdout);
		return (false);
	}

	if (files.size() < (u32)numFiles) {
		float p = (float)files.size() / numFiles * 100.0f;
		fprintf(stdout, "\rconvert to RPIC...%d%%\x1b[K", (s32)p);
		fflush(stdout);
		return (false);
	}

	fprintf(stdout, "\rconvert to RPIC...done.\n");
	fflush(stdout);
	return (true);
}

//--------------------------------------------------------------------------------------------------
// CopyClut
// Desc		: clutファイルを写す 
// Param	: 元のファイル名 
//			: 出力ファイル名 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
static s32 CopyClut(const char *src, const char *dest)
{
	FILE *in = fopen(src, "rb");
	if (!in) {
		return (-1);
	}

	// ヘッダと、最大512色 
	u8 buff[sizeof(C62IMAGEHEADER) + (512 * 2)];
	size_t size = fread(buff, 1, sizeof(buff), in);
	fclose(in);
	if (size <= sizeof(C62IMAGEHEADER)) {
		return (-1);
	}

	FILE *out = fopen(dest, "wb");
	if (!out) {
		return (-1);
	}
	size_t written = fwrite(buff, 1, size, out);
	fclose(out);
	return ((written == size) ? 0 : -1);
}
//--------------------------------------------------------------------------------------------------
// ExtractAudioToAdp
// Desc		: 動画から音声を取り出し、audioconv adp経由でadpファイルを生成する 
//			: チャンネル数はffmpegが吐いたwavから自動判別する(audioconvは--channels必須のため) 
//--------------------------------------------------------------------------------------------------
s32 ExtractAudioToAdp(
	const std::string &inputfile,
	s32 sampleType,
	s32 line,
	const std::string &outBase,
	s32 *outChannels)
{
	fprintf(stdout, "output ADP...");
	fflush(stdout);

	MediaUtility ffmpeg = MediaUtility("ffmpeg");
	if (!ffmpeg.isReady()) {
		fprintf(stderr, "ffmpeg is not found.\n");
		return (-1);
	}

	MediaUtility audioconv = MediaUtility("audioconv");
	if (!audioconv.isReady()) {
		fprintf(stderr, "audioconv is not found.\n");
		return (-1);
	}

	// 動画からwavを取り出す(チャンネル数は強制せず、動画のもの(通常ステレオ)をそのまま) 
	ffmpeg.clearParameters();
	ffmpeg.addParameter("-hide_banner");
	ffmpeg.addParameter("-v");
	ffmpeg.addParameter("error");
	ffmpeg.addParameter("-y");
	ffmpeg.addParameter("-i");
	ffmpeg.addParameter(inputfile.c_str());
	ffmpeg.addParameter("tmp.wav");
	if (!ffmpeg.startProcess()) {
		ffmpeg.deleteFile("tmp.wav");
		return (-1);
	}

	// wavのチャンネル数を見て1ch/2chを判別する(3ch以上は2ch=ステレオ扱い) 
	s32 channels;
	{
		WavReader wav = WavReader();
		if (wav.open("tmp.wav") < 0) {
			ffmpeg.deleteFile("tmp.wav");
			fprintf(stderr, "cannot open extracted wav.\n");
			return (-1);
		}
		channels = (wav.channels() == 1) ? 1 : 2;
		wav.close();
	}

	// audioconv adp へ渡す 
	audioconv.addParameter("adp");
	audioconv.addParameter("-o");
	audioconv.addParameter(outBase.c_str());
	audioconv.addParameter("--sample=%d", sampleType);
	audioconv.addParameter("--channels=%d", channels);
	audioconv.addParameter("--line=%d", line);
	audioconv.addParameter("tmp.wav");
	if (!audioconv.executeCommand()) {
		audioconv.deleteFile("tmp.wav");
		return (-1);
	}
	audioconv.deleteFile("tmp.wav");

	*outChannels = channels;

	fprintf(stdout, "done.\n");
	fflush(stdout);
	return (0);
}

//--------------------------------------------------------------------------------------------------
// ExtractVideoToRmpv
// Desc		: 動画からbmp連番を取り出し、imageconv c6271 経由でrmpvファイルを生成する 
//			: 24bppはdct、7-4bppはrle（パレットは動画全体で1つ） 
// Param	: 入力動画ファイル 
//			: bit per pixel(24/7/6/5/4) 
//			: フレームレート(60の約数、30以下) 
//			: 量子化レベル(0-15。-1=auto。dctのときだけ使う) 
//			: 出力rmpvファイル名(拡張子込み) 
//			: clutベース名(拡張子なし。bpp!=24のとき clutBase+".clut" を出力。空文字なら出力しない) 
//			: 幅を受け取るポインタ 
//			: 高さを受け取るポインタ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ExtractVideoToRmpv(
	const std::string &inputfile,
	s32 bpp,
	s32 frameRate,
	s32 qc,
	const std::string &outRmpvFile,
	const std::string &clutBase,
	u16 *outWidth,
	u16 *outHeight)
{
	MediaUtility ffmpeg = MediaUtility("ffmpeg");
	if (!ffmpeg.isReady()) {
		fprintf(stderr, "ffmpeg is not found.\n");
		return (-1);
	}

	std::vector<std::string> files;
	u16 width = 0, height = 0;
	s32 result;

	// BMPを出力 
	{
		fprintf(stdout, "output BMP...");
		fflush(stdout);

		std::string out = "frames/%%05d.bmp";	// 65535が最大フレーム数 
		std::string vf = "fps=" + std::to_string(frameRate);

		ffmpeg.createDirectory("frames");

		ffmpeg.clearParameters();
		ffmpeg.addParameter("-hide_banner");
		ffmpeg.addParameter("-v");
		ffmpeg.addParameter("error");
		ffmpeg.addParameter("-y");
		ffmpeg.addParameter("-i");
		ffmpeg.addParameter(inputfile.c_str());
		ffmpeg.addParameter("-vf");
		ffmpeg.addParameter(vf.c_str());
		ffmpeg.addParameter("-pix_fmt");
		ffmpeg.addParameter("bgr24");
		ffmpeg.addParameter("-frames:v");
		ffmpeg.addParameter("65535");
		ffmpeg.addParameter(out.c_str());

		if (!ffmpeg.startProcess()) {
			ffmpeg.deleteFile(out.c_str());
			return (-1);
		}

		fprintf(stdout, "done.\n");
		fflush(stdout);
	}

	// bmpファイル名リストを取得 
	if (!ffmpeg.findFiles(files, "frames", "*.bmp") || files.empty()) {
		ffmpeg.deleteDirectory("frames");
		fprintf(stderr, "not found bmp files.\n");
		return (-1);
	}

	// ファイル名リストを出力する(imageconvの@fileインダイレクト用) 
	{
		fprintf(stdout, "output framefiles...");
		fflush(stdout);

		FILE *fp = fopen("FRAMEFILES", "w");
		if (fp) {
			for (s32 i = 0; i < (s32)files.size(); i++) {
				fprintf(fp, "%s\n", files[i].c_str());
			}
			fclose(fp);
		}
		else {
			fprintf(stderr, "cannot output framefiles.\n");
			return (-1);
		}

		fprintf(stdout, "done.\n");
		fflush(stdout);
	}

	// ビットマップスケーラー 
	{
		fprintf(stdout, "scale bitmaps...");
		fflush(stdout);

		BitmapScaler scaler;
		for (s32 i = 0; i < (s32)files.size(); i++) {
			scaler.scaleAndOutput(files[i].c_str());
			if (i == 0) {
				width = (u16)scaler.width();
				height = (u16)scaler.height();
			}
		}

		fprintf(stdout, "done.\n");
		fflush(stdout);
	}

	// bmp -> rpic のコンバート(imageconv c6271 dct / rle)
	// 進捗はRmpvProcessCallback内で表示されている 
	{
		MediaUtility imageconv = MediaUtility("imageconv");
		imageconv.addParameter("c6271");
		if (bpp == 24) {
			imageconv.addParameter("dct");
			imageconv.addParameter("--qc=%d", qc);
		}
		else {
			// clutはframesに出しておいて、あとで出力先へ写す 
			imageconv.addParameter("rle");
			imageconv.addParameter("--bpp=%d", bpp);
			imageconv.addParameter("--common-clut=frames/movie");
		}
		imageconv.addParameter("@FRAMEFILES");

		const s32 numFiles = (s32)files.size();
		bool ret = imageconv.executeCommandAsync(
			1000, RmpvProcessCallback, (void*)&numFiles);
		if (ret) {
			imageconv.deleteDirectory("frames");
			return (-1);
		}

		imageconv.deleteFile("FRAMEFILES");

		// clutを出力する 
		if ((bpp != 24) && !clutBase.empty()) {
			std::string outClut = clutBase + ".clut";
			if (CopyClut("frames/movie.clut", outClut.c_str()) < 0) {
				imageconv.deleteDirectory("frames");
				fprintf(stderr, "cannot output clut file: %s\n", outClut.c_str());
				return (-1);
			}
		}
	}

	// rmpvを出力する 
	{
		MediaUtility nul = MediaUtility("nul");

		files.clear();
		if (!nul.findFiles(files, "frames", "*.rpic") || files.empty()) {
			nul.deleteDirectory("frames");
			fprintf(stderr, "not found rpic files.\n");
			return (-1);
		}

		RmpvEncoder enc = RmpvEncoder(outRmpvFile.c_str(), frameRate, width, height, bpp);

		// ここではヘッダ検証とサイズ取得のみ(データ本体はflush()まで読まない) 
		const s32 numFiles = (s32)files.size();
		s32 err = 0;
		for (s32 i = 0; i < numFiles; i++) {
			if (enc.addImage(files[i].c_str()) < 0) {
				err++;
			}
			RmpvFlushProgressCallback(i, numFiles);
		}
		if (err > 0) {
			nul.deleteDirectory("frames");
			fprintf(stderr, "\nfailed to add %d frame(s).\n", err);
			return (-1);
		}

		result = enc.flush();
		nul.deleteDirectory("frames");
		if (result < 0) {
			fprintf(stderr, "\n");
			return (-1);
		}

		fprintf(stdout, "\routput RMPV...done.\x1b[K\n");
		fflush(stdout);
	}

	*outWidth = width;
	*outHeight = height;
	return (0);
}
