//--------------------------------------------------------------------------------------------------
// File		: mixviewer.cpp
// Desc		: MIXビューワー 
//--------------------------------------------------------------------------------------------------
#include "mixviewer.h"
#include <stdio.h>
#include <math.h>
#include <vector>
#include <algorithm>

// オーディオデバイスの定義  
// ベースクロックが42.95MHz、その1/6分周でオーディオクロック 
#define	SYSTEM_OSC_HZ			(42954540)				// 42.95MHz
#define	AUDIO_OSC_HZ			(SYSTEM_OSC_HZ / 6)		// 7.15909MHz

// NTSCのラインクロック3.579545MHzでラインあたり227.5クロック。
// このシステムでは7.15909MHzで動作するため、ラインあたり455クロック
#define	AUDIO_TICK_PER_LINE		(455)


// MIX 
#define	MIX_TAG						(0x0058494d)
#define	MIX_SECTOR_SIZE				(0x800)

// ADPCMサンプリングレートタイプ 
#define	MIX_ADP_SAMPLE_RATE_4kHz	(0x1)
#define	MIX_ADP_SAMPLE_RATE_8kHz	(0x2)
#define	MIX_ADP_SAMPLE_RATE_16kHz	(0x3)
#define	MIX_ADP_SAMPLE_RATE_32kHz	(0x4)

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

// プロトタイプ 
static void AudioCallback(void *userdata, Uint8 *stream, int len);

//--------------------------------------------------------------------------------------------------
// AudioCallback
// Desc		: SDLのプルコールバック 
// Param	: ユーザーデータ 
//			: 書き込み先 
//			: 要求サイズ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void AudioCallback(void *userdata, Uint8 *stream, int len)
{
	MixViewer *mixViewer = (MixViewer*)userdata;
	mixViewer->outputAudio(stream, len);
}


//--------------------------------------------------------------------------------------------------
// MixViewer
// Desc		: コンストラクタ 
// Param	: アプリ名 
//			: バージョン 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
MixViewer::MixViewer(u8 *img, u8 *clut, const char *appName, const char *version)
	: RmpvViewer(img, clut, appName, version)
{
	for (s32 i = 0; i < 2; i++) {
		mAdpChan[i] = new AdpcmChannel();
	}
	mAudioDev = 0;
	mAudioChanNum = 0;

	// ヘッダからイメージサイズを取り出しておく 
	MIX_FILE_HEADER *mixHead = (MIX_FILE_HEADER*)mFileData;
	mImageWidth = 256;
	mImageHeight = mixHead->kr_block_num * 16;
}
//--------------------------------------------------------------------------------------------------
// ~MixViewer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
MixViewer::~MixViewer()
{
	for (s32 i = 0; i < 2; i++) {
		delete mAdpChan[i];
	}
}
//--------------------------------------------------------------------------------------------------
// show
// Desc		: 表示 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 MixViewer::show()
{
	// RLEはclutがないと表示できない 
	MIX_FILE_HEADER *mixHead = (MIX_FILE_HEADER*)mFileData;
	if ((mixHead->type == MIX_TYPE_RLE) && !mClut) {
		fprintf(stderr, "this file needs clut.\n");
		return (-1);
	}

	// 初期化 
	s32 result = SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
	if (result < 0) {
		fprintf(stderr, "%s\n", SDL_GetError());
		return (-1);
	}

	// ウィンドウ作成 
	SDL_Window *window = CreateViewerWindow();
	if (!window) {
		SDL_Quit();
		fprintf(stderr, "%s\n", SDL_GetError());
		return (-1);
	}

	// 描画を初期化 
	result = SetupRender(window);
	if (result < 0) {
		return (-1);
	}

	// 再生 
	Play();

	// 終了 
	SDL_DestroyWindow(window);
	SDL_Quit();
	return (0);	
}
//--------------------------------------------------------------------------------------------------
// outputAudio
// Desc		: SDLのオーディオコールバックで呼ばれる実際のオーディオプロセス 
// Param	: 出力先バッファ 
//			: バッファサイズ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MixViewer::outputAudio(u8 *outStream, s32 outBytes)
{
	// クリア 
	memset(outStream, 0, outBytes);

	// 出力チャンネル数（片方）
	// 出力サンプル数(片ch) = outBytes / (2ch × 2bytes)
	const s32 outSamples = outBytes / (2 * sizeof(s16));

	// バッファ 
	std::vector<float> mixedL(outSamples, 0.0f);
	std::vector<float> mixedR(outSamples, 0.0f);

	// リサンプルとミキシング 
	for (s32 i = 0; i < mAudioChanNum; i++) {
		std::vector<float> tmpL(outSamples, 0.0f);
		std::vector<float> tmpR(outSamples, 0.0f);
		mAdpChan[i]->get(tmpL.data(), tmpR.data(), outSamples);
		for (s32 j = 0; j < outSamples; j++) {
			mixedL[j] += tmpL[j];
			mixedR[j] += tmpR[j];
		}
	}

	// モノラルのときはRにコピー 
	if (mAudioChanNum == 1) {
		mixedR = mixedL;
	}

	// インターリーブ 
	s16 *dest = (s16*)outStream;
	for (s32 i = 0; i < outSamples; i++) {
		dest[i * 2 + 0] = (s16)(std::clamp(mixedL[i], -1.0f, 1.0f) * 32767.0f);
		dest[i * 2 + 1] = (s16)(std::clamp(mixedR[i], -1.0f, 1.0f) * 32767.0f);
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// InitAudio
// Desc		: オーディオの初期化 
// Param	: サンプリング周波数タイプ  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 MixViewer::InitAudio()
{
	// デバイス初期化  
	SDL_AudioSpec desired, obtained;
	desired.freq = ADP_OUT_FREQ;
	desired.format = AUDIO_S16;
	desired.channels = 2;
	desired.samples = ADP_OUT_FRAME_SAMPLES;
	desired.callback = AudioCallback;
	desired.userdata = this;

	// 作成 
	mAudioDev = SDL_OpenAudioDevice(
		NULL,
		0,
		&desired,
		&obtained,
		0);
	if (!mAudioDev) {
		fprintf(stderr, "%s\n", SDL_GetError());
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// CloseAudio
// Desc		: オーディオをクローズする 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MixViewer::CloseAudio()
{
	// オーディオ閉じ 
	if (mAudioDev) {
		SDL_CloseAudioDevice(mAudioDev);
	}
}
//--------------------------------------------------------------------------------------------------
// AudioProcess
// Desc		: オーディオ処理 
// Param	: オーディオのクロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MixViewer::AudioProcess(u64 ticks)
{
	//SDL_LockAudioDevice(mAudioDev);
	for (s32 i = 0; i < 2; i++) {
		u64 interval = mAdpChan[i]->fetchIntervalLines();
		u64 lineInPeriod =  (ticks / AUDIO_TICK_PER_LINE) % interval; 
		if (lineInPeriod == 0) {
			mAdpChan[i]->fetch();
		}
		mAdpChan[i]->process32k(lineInPeriod);
	}
	//SDL_UnlockAudioDevice(mAudioDev);
}
//--------------------------------------------------------------------------------------------------
// Play
// Desc		: 再生 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MixViewer::Play()
{
	MIX_FILE_HEADER *mixHead = (MIX_FILE_HEADER*)mFileData;

	// サンプリング周波数を求める  
	s32 line_num = (mixHead->adp_type & 0x40) ? 262 : 263;
	u32 line_freq = 60 * line_num;		// ラインあたりの周波数 
	u32 rate32k = line_freq * 2;		// 32kHzの実際のサンプリングレート 

	// PRICとしてデコードするため 
	C62IMAGEHEADER rpicHead = {
		C62IMG_TYPE_RPIC,
		24,
		0,					// サイズ不定 
		(u16)mImageWidth,
		(u16)mImageHeight,
		{
			mixHead->kr_block_num
		}
	};

	// パレットありかどうか  
	if (mixHead->type == MIX_TYPE_RLE) {
		C62IMAGEHEADER *clutHead = (C62IMAGEHEADER*)mClut;
		rpicHead.bpp = clutHead->bpp;
	}

	// オーディオ初期化 
	s32 freq_type = (mixHead->adp_type & 0xf);
	u32 channels = (mixHead->adp_type & 0x80) ? 2 : 1;
	if (channels > 0) {
		s32 result = InitAudio();
		if (result < 0) {
			CloseAudio();
			channels = 0;
		}
		else {
			SDL_PauseAudioDevice(mAudioDev, 0);
		}

		// 周波数タイプを設定。1=4kHz,2=8kHz,3=16kHz,4=32kHz
		mAudioChanNum = channels;
		for (s32 i = 0; i < mAudioChanNum; i++) {
			mAdpChan[i]->reset();
			mAdpChan[i]->setFreqType(freq_type);
			mAdpChan[i]->setRate(rate32k);
		}
	}

	// データポインタを取得しておく 
	u8 *headCurrent = mFileData + sizeof(MIX_FILE_HEADER);
	std::vector<u8*> videoPtrs;
	{
		MIX_FRAME_HEADER *head = (MIX_FRAME_HEADER*)headCurrent;
		u8 *data = mFileData + MIX_SECTOR_SIZE * mixHead->header_sector;
		while (head->type != MIX_EOF) {
			switch (head->type) {
			case MIX_VID:
				videoPtrs.push_back(data);
				data += head->size;
				break;
			case MIX_AdL:
				if (channels > 0) {
					for (s32 i = 0; i < head->size; i += 2) {
						u8 l = data[i+0];
						u8 h = data[i+1];
						mAdpChan[0]->pushData((h << 8) | l);
					}
					data += head->size;
				}
				break;
			case MIX_AdR:
				if (channels > 1) {
					for (s32 i = 0; i < head->size; i += 2) {
						u8 l = data[i+0];
						u8 h = data[i+1];
						mAdpChan[1]->pushData((h << 8) | l);
					}
					data += head->size;
				}
				break;
			}
			head++;
		}
	}

	// 情報を表示してみる？ 
	fprintf(stdout, "%s\n", mixHead->label);
	fprintf(stdout, "file_type=%s\n", mixHead->type == 0 ? "DCT" : "RLE");
	fprintf(stdout, "frame_rate=%d\n", mixHead->frame_rate);
	fprintf(stdout, "frame_count=%d\n", videoPtrs.size());
	fprintf(stdout, "audio_channels=%d\n", channels);
	fprintf(stdout, "adpcm_rate=%dkHz\n", rate32k / (1 << (4 - freq_type)));
	fprintf(stdout, "duration=%dsec\n", videoPtrs.size() / mixHead->frame_rate);

	// 開始 
	fprintf(stdout, "start playing...");

	bool running = true;
	u64 audio_ticks = 0;
	u32 video_frame = 0;
	u32 video_timing = 0;
	u32 video_frame_timing = 60 / mixHead->frame_rate;
	u64 frame_ticks = SDL_GetPerformanceFrequency() / 60;
	u64 next_frame_time = SDL_GetPerformanceCounter();

	// 処理ループ 
	while (running) {

		// エミュレーション処理 
		{
			// ライン処理（オーディオ用） 
			for (s32 lineno = 0; lineno < line_num; lineno++) {
				AudioProcess(audio_ticks);
				audio_ticks += AUDIO_TICK_PER_LINE;
			}

			// タイミングチェック  
			if ((video_timing++ % video_frame_timing) == 0) {
				video_timing %= video_frame_timing;

				// 回す 
				mFrameNo = video_frame;	// 現在のフレーム番号 
				if (video_frame < videoPtrs.size()) {
					MIX_FRAME_HEADER *mixFrame = (MIX_FRAME_HEADER*)headCurrent;
					while (mixFrame->type != MIX_EOF) {
						switch (mixFrame->type) {
						case MIX_VID:
							rpicHead.size = mixFrame->size;
							TransImage(&rpicHead, videoPtrs[video_frame]);
							video_frame++;
							break;
						case MIX_AdL:
							StartStream(0);
							break;
						case MIX_AdR:
							StartStream(1);
							break;
						case MIX_AnL:
							StopStream(0);
							break;
						case MIX_AnR:
							StopStream(1);
							break;
						case MIX_NOP:
						case MIX_NUL:
							//fprintf(stdout, "MIX_NULL or MIX_NOP\n");
							break;
						default:
							break;
						}
	
						// データを進める 
						headCurrent += sizeof(MIX_FRAME_HEADER);
						mixFrame = (MIX_FRAME_HEADER*)headCurrent;
	
						// VIDが来たら抜ける 
						if (mixFrame->type == MIX_VID) {
							break;
						}
					}
	
					// 終了チェック  
					running = (mixFrame->type != MIX_EOF);
				}
			}
		}

		// 17msec待つ 
		{
			u64 now = SDL_GetPerformanceCounter();
			if (now < next_frame_time) {
				s64 remaining_ms = (s64)(next_frame_time - now) * 1000 / SDL_GetPerformanceFrequency();
				if (remaining_ms > 1) {
					SDL_Delay((u32)(remaining_ms - 1));
				}
				while (SDL_GetPerformanceCounter() < next_frame_time) {
					;
				}  // スピンループ
			}
		}

		// 更新 
		next_frame_time += frame_ticks;

		// フレーム処理 
		RenderFrame();

		// イベントまち 
		SDL_Event ev;
		if (SDL_PollEvent(&ev)) {
			if (ev.type == SDL_QUIT) {
				running = false;
			}
		}

#if 0
		// fps
		{
			static u64 prev_time = 0;
			u64 now = SDL_GetPerformanceCounter();
			if (prev_time > 0) {
				double fps = (double)SDL_GetPerformanceFrequency() / (now - prev_time);
				fprintf(stderr, "fps=%.2f\n", fps);
			}
			prev_time = now;
		}
#endif
	}

	// オーディオクローズ 
	if (channels > 0) {
		SDL_PauseAudioDevice(mAudioDev, 1);
		CloseAudio();
	}
	fprintf(stdout, "end.\n");
}

