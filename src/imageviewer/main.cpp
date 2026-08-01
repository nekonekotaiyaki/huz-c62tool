//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: エントリー 
//--------------------------------------------------------------------------------------------------
#include "common.h"
#include "c62img.h"
#include "supdec.h"
#include "raindec.h"
#include "kingdec.h"
#include "aurdec.h"
#include "imgviewer.h"
#include "apicviewer.h"
#include "rmpvviewer.h"
#include "mixviewer.h"
#include <stdio.h>
#include <string.h>

// アプリ情報 
#define	APP_NAME		("imageviewer")
#define	APP_VERSION		("0.01")

// MIX
#define	MIX_TAG			(0x0058494d)

//--------------------------------------------------------------------------------------------------
// プロトタイプ 
//--------------------------------------------------------------------------------------------------
static void PrintUsage();


//--------------------------------------------------------------------------------------------------
// PrintUsage
// Desc		: ユーセージを表示する 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void PrintUsage()
{
	printf("%s input [clut]\n", APP_NAME);
}

//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ 
// Param	: おまじない 
// Return	: おまじない 
//--------------------------------------------------------------------------------------------------
int main(int argc, char *argv[])
{
	// パラメータが足りない 
	if (argc < 2) {
		PrintUsage();
		return (0);
	}

	// 読み込み 
	u8 *image = nullptr;
	u8 *clut = nullptr;
	{
		char *imagefile = argv[1];
		char *clutfile = nullptr;
		if (argc == 3) {
			clutfile = argv[2];
		}

		FILE *fp;
		u32 size;
		
		// イメージファイルを読み込む 
		fp = fopen(imagefile, "rb");
		if (!fp) {
			fprintf(stderr, "cannot open file: %s\n", imagefile);
			return (-1);
		}
		fseek(fp, 0, SEEK_END);
		size = ftell(fp);
		fseek(fp, 0, SEEK_SET);
		image = new u8[size];
		fread(image, size, 1, fp);
		fclose(fp);


		// Clutを読み込む 
		if (clutfile) {
			fp = fopen(clutfile, "rb");
			if (!fp) {
				delete[] image;
				fprintf(stderr, "cannot open file: %s\n", clutfile);
				return (-1);
			}
			fseek(fp, 0, SEEK_END);
			size = ftell(fp);
			fseek(fp, 0, SEEK_SET);
			clut = new u8[size];
			fread(clut, size, 1, fp);
			fclose(fp);

			// clutかどうか 
			u8 type;
			memcpy(&type, clut, 1);
			if (type != C62IMG_TYPE_CLUT) {
				delete[] image;
				delete[] clut;
				fprintf(stderr, "invalid clut file.\n");
				return (-1);
			}
		}
	}

	// ファイルタイプを取得 
	u32 type;
	memcpy(&type, image, 4);
	if (type != MIX_TAG) {
		type &= 0xff;
	}

	Viewer *viewer = nullptr;
	switch (type) {
	case C62IMG_TYPE_SSG:
	case C62IMG_TYPE_SCG:
		viewer = new ImageViewer(new SupDecoder(), image, clut, APP_NAME, APP_VERSION);
		break;
	case C62IMG_TYPE_KCG:
	case C62IMG_TYPE_KPIC:
		viewer = new ImageViewer(new KingDecoder(), image, clut, APP_NAME, APP_VERSION);
		break;
	case C62IMG_TYPE_APIC:
	case C62IMG_TYPE_APPK:
		viewer = new ApicViewer(image, clut, APP_NAME, APP_VERSION);
		break;
	case C62IMG_TYPE_RPIC:
		viewer = new ImageViewer(new RainbowDecoder(false), image, clut, APP_NAME, APP_VERSION);
		break;
	case C62IMG_TYPE_RMPV:
		viewer = new RmpvViewer(image, clut, APP_NAME, APP_VERSION);
		break;
	case MIX_TAG:
		viewer = new MixViewer(image, clut, APP_NAME, APP_VERSION);
		break;
	default:
		fprintf(stderr, "unknown file type.\n");
		return (-1);
	}

	// 表示 
	s32 result = viewer->show();

	// ビュワー破棄  
	delete viewer;

	// 破棄 
	if (image) {
		delete[] image;
	}
	if (clut) {
		delete[] clut;
	}
	return (result);
}

