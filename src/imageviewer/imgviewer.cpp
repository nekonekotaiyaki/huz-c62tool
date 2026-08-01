//--------------------------------------------------------------------------------------------------
// File		: imgviewer.cpp
// Desc		: 画像ビューワー 
//--------------------------------------------------------------------------------------------------
#include "imgviewer.h"
#include <stdio.h>


//--------------------------------------------------------------------------------------------------
// ImagegViewer
// Desc		: コンストラクタ 
// Param	: デコーダ 
//			: イメージデータ  
//			: CLUTデータ  
//			: アプリ名  
//			: バージョン 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ImageViewer::ImageViewer(Decoder *dec, u8 *img, u8 *clut, const char *appName, const char *version)
	: Viewer(dec, appName, version)
{
	// デコードしておく 
	s32 result = dec->exec(img, clut);
	//printf("%d\n", result);
	mIsDecoded = result == 0;	
}
//--------------------------------------------------------------------------------------------------
// ~ImageViewer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ImageViewer::~ImageViewer()
{
}
//--------------------------------------------------------------------------------------------------
// show
// Desc		: 表示 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ImageViewer::show()
{
	// デコードに失敗している 
	if (!mIsDecoded) {
		printf("image is not decoded.\n");
		return (-1);
	}
	//printf("hya\n");

	// 初期化 
	s32 result = SDL_Init(SDL_INIT_VIDEO);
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

	// レンダラー作成 
	SDL_Renderer *renderer = SDL_CreateRenderer(
		window, -1, SDL_RENDERER_ACCELERATED);
	if (!renderer) {
		SDL_DestroyWindow(window);
		SDL_Quit();
		fprintf(stderr, "%s\n", SDL_GetError());
		return (-1);
	}

	// 24bitビットマップを32bitに  
	SDL_Texture *imgTex;
	u32 imgWidth = mDecoder->width();
	u32 imgHeight = mDecoder->height();
	{
		SDL_Surface *srcImg = SDL_CreateRGBSurfaceFrom(
			mDecoder->data(),
			imgWidth,
			imgHeight,
			24,
			mDecoder->pitch(),
			0xff0000,
			0x00ff00,
			0x0000ff,
			0);
		if (!srcImg) {
			SDL_DestroyRenderer(renderer);
			SDL_DestroyWindow(window);
			SDL_Quit();
			fprintf(stderr, "%s\n", SDL_GetError());
			return (-1);
		}

		// 32bit
		SDL_Surface *destImg = SDL_ConvertSurfaceFormat(
			srcImg, SDL_PIXELFORMAT_ARGB8888, 0);
		if (!destImg) {
			SDL_FreeSurface(srcImg);
			SDL_DestroyRenderer(renderer);
			SDL_DestroyWindow(window);
			SDL_Quit();
			fprintf(stderr, "%s\n", SDL_GetError());
			return (-1);
		}

		// テクスチャに 
		imgTex = SDL_CreateTextureFromSurface(renderer, destImg);
		if (!imgTex) {
			SDL_FreeSurface(srcImg);
			SDL_FreeSurface(destImg);
			SDL_DestroyRenderer(renderer);
			SDL_DestroyWindow(window);
			SDL_Quit();
			fprintf(stderr, "%s\n", SDL_GetError());
			return (-1);
		}

		// 破棄 
		SDL_FreeSurface(srcImg);
		SDL_FreeSurface(destImg);
	}

	// スケーリング 
	SDL_Rect destRect;
	float scaleX = (float)mWindowWidth / imgWidth;
	float scaleY = (float)mWindowHeight / imgHeight;
	float scale = (scaleX < scaleY) ? scaleX : scaleY;
	destRect.w = imgWidth * scale;
	destRect.h = imgHeight * scale;
	destRect.x = (mWindowWidth - destRect.w) / 2;
	destRect.y = (mWindowHeight - destRect.h) / 2;

	// 描画 
	SDL_RenderClear(renderer);
	SDL_RenderCopy(renderer, imgTex, NULL, &destRect);
	SDL_RenderPresent(renderer);

	// 待ち 
	SDL_Event ev;
	bool running = true;
	while (running) {
		if (SDL_WaitEvent(&ev)) {
			if (ev.type == SDL_QUIT) {
				running = false;
			}
		}
	}

	// 終了 
	SDL_DestroyTexture(imgTex);
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	SDL_Quit();
	return (0);	
}

