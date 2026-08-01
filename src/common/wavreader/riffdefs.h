//--------------------------------------------------------------------------------------------------
// File		: riffdefs.h
// Desc		: RIFF用のフォーマット定義 
//--------------------------------------------------------------------------------------------------
#ifndef	__RIFF_DEFS_H__
#define	__RIFF_DEFS_H__

// PCMフォーマット 
#define RIFF_FORMAT_PCM		(0x0001)
#define RIFF_FORMAT_ADPCM	(0x0c62)


// タグ 
#define	TAG_RIFF			MAKE_TAG('R', 'I', 'F', 'F')
#define	TAG_WAVE			MAKE_TAG('W', 'A', 'V', 'E')
#define	TAG_FMT				MAKE_TAG('f', 'm', 't', ' ')
#define	TAG_DATA			MAKE_TAG('d', 'a', 't', 'a')

// 扱うフォーマットを定義 
#define	WAV_FORMAT_UNKNOWN	(-1)
#define	WAV_FORMAT_MONO8	(0)
#define	WAV_FORMAT_MONO16	(1)
#define	WAV_FORMAT_STEREO8	(2)
#define	WAV_FORMAT_STEREO16	(3)


#endif	// __RIFF_DEFS_H__
