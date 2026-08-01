//--------------------------------------------------------------------------------------------------
// File		: viewer.cpp
// Desc		: ビューワー基底クラス  
//--------------------------------------------------------------------------------------------------
#include "viewer.h"

// 定義 
#define	WINDOW_SCALE	(2)
#define	WINDOW_WIDTH	(256 * WINDOW_SCALE)
#define	WINDOW_HEIGHT	(256 * WINDOW_SCALE)

//--------------------------------------------------------------------------------------------------
// Viewer
// Desc		: コンストラクタ 
// Param	: デコーダ 
//			: アプリ名  
//			: バージョン 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Viewer::Viewer(Decoder *dec, const char *appName, const char *version)
{
	std::string name = std::string(appName);
	std::string ver = std::string(version);
	mTitle = name + " " + ver;
	mWindowWidth = WINDOW_WIDTH;
	mWindowHeight = WINDOW_HEIGHT;
	mDecoder = dec;
}
//--------------------------------------------------------------------------------------------------
// ~Viewer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Viewer::~Viewer()
{
	if (mDecoder) {
		delete mDecoder;
	}
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// CreateViewerWindow
// Desc		: SDLでウィンドウを作成する  
// Param	: なし 
// Return	: SDL_Windowへのポインタ 
//--------------------------------------------------------------------------------------------------
SDL_Window *Viewer::CreateViewerWindow()
{
	SDL_Window *window = SDL_CreateWindow(
		mTitle.c_str(),
		SDL_WINDOWPOS_UNDEFINED,
		SDL_WINDOWPOS_UNDEFINED,
		mWindowWidth,
		mWindowHeight,
		0);
	return (window);
}

