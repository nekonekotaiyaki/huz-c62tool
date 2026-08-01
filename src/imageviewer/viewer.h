//--------------------------------------------------------------------------------------------------
// File		: viewer.h
// Desc		: ビューワー基底クラス  
//--------------------------------------------------------------------------------------------------
#ifndef	__VIEWER_H__
#define	__VIEWER_H__

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>

#include "common.h"
#include "decoder.h"
#include <string>

class Viewer {
public:
	Viewer(Decoder *dec, const char *appName, const char *version);
	virtual ~Viewer();
	virtual s32 show() = 0;

protected:
	SDL_Window *CreateViewerWindow();

	std::string	mTitle;
	u32			mWindowWidth;
	u32			mWindowHeight;
	Decoder		*mDecoder;
};

#endif	// __VIEWER_H__
