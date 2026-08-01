//--------------------------------------------------------------------------------------------------
// File		: mixviewer.h
// Desc		: 画像ビューワー 
//--------------------------------------------------------------------------------------------------
#ifndef	__MIX_VIEWER_H__
#define	__MIX_VIEWER_H__

#include "rmpvviewer.h"
#include "adpcmchan.h"


class MixViewer : public RmpvViewer {
public:
	MixViewer(u8 *img, u8 *clut, const char *appName, const char *version);
	virtual ~MixViewer();
	virtual s32 show() override;

	// コールバック用 
	void outputAudio(u8 *buff, s32 len);

private:
	void Play();
	s32 InitAudio();
	void AudioProcess(u64 ticks);
	void CloseAudio();

	inline void StartStream(u32 chan) {
		mAdpChan[chan]->play();
	}
	inline void StopStream(u32 chan) {
		mAdpChan[chan]->stop();
	}
	inline bool IsStreamPlaying(u32 chan) {
		return (mAdpChan[chan]->isPlaying());
	}

	SDL_AudioDeviceID	mAudioDev;
	AdpcmChannel		*mAdpChan[2];
	u32					mAudioChanNum;
};

#endif	// __MIX_VIEWER_H__
