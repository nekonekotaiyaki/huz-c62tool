//--------------------------------------------------------------------------------------------------
// File		: bmpreader.h
// Desc		: ビットマップリーダー 
//--------------------------------------------------------------------------------------------------
#include "bmpreader.h"
#include <stdio.h>
#include <string.h>

//--------------------------------------------------------------------------------------------------
// BitmapReader
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
BitmapReader::BitmapReader()
{
}
//--------------------------------------------------------------------------------------------------
// ~BitmapReader
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
BitmapReader::~BitmapReader()
{
}
//--------------------------------------------------------------------------------------------------
// fromFile
// Desc		: ビットマップを読み出す 
// Param	: ファイル名 
//			: イメージを受け取るポインタへのポインタ 
//			: CLUTを受け取るポインタへのポインタ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 BitmapReader::fromFile(const char *filename, Image **image, Clut **clut)
{
	FILE *fp = fopen(filename, "rb");
	if (!fp) {
		fprintf(stderr, "cannot open file.: %s\n", filename);
		return (-1);
	}

	// ファイルヘッダ 
	u32 imageTopAddr;
	{
		u8 fileHeader[14];
		if (fread(fileHeader, 14, 1, fp) != 1) {
			fprintf(stderr, "bitmap read fileheader error.: %s\n", filename);
			fclose(fp);
			return (-1);
		}

		// チェック 
		u8 *p = fileHeader;
		u16 type;

		// ビットマップじゃないっぽい 
		memcpy(&type, p, 2);
		if (type != 0x4d42) {
			fprintf(stderr, "bitmap type error.: %s\n", filename);
			fclose(fp);
			return (-1);
		}

		// bfOffBits
		memcpy(&imageTopAddr, p + 10, 4);
	}

	// インフォヘッダ 
	u32 w, h;
	u16 bpp;
	u32 format;
	u32 numClut;
	u32 mask[3];
	{
		u8 infoHeader[40];
		if (fread(infoHeader, 40, 1, fp) != 1) {
			fprintf(stderr, "bitmap read infoheader error.: %s\n", filename);
			fclose(fp);
			return (-1);
		}

		// 情報を取り出す 
		u8 *p = infoHeader;
		u32 compression;

		p += 4;	// biSize
		memcpy(&w, p, 4); p += 4;
		memcpy(&h, p, 4); p += 4;
		p += 2;	// biPlanes
		memcpy(&bpp, p, 2); p += 2;
		memcpy(&compression, p, 4); p += 4;
		p += 12;	// biSizeImage, biXPelsPerMeter, biYPelsPerMeter
		memcpy(&numClut, p, 4); p += 4;

		// さすがに4bit未満はサポートしない 
		if (bpp < 4) {
			fprintf(stderr, "illegal bit per pixel.: %s, %d\n", filename, bpp);
			fclose(fp);
			return (-1);
		}

		// 16bitのときはBI_BITFIELDSのみ 
		if ((bpp == 16) && (compression != 3)) {
			fprintf(stderr, "illegal 16bit format.: %s\n", filename);
			fclose(fp);
			return (-1);
		}

		// 圧縮タイプのチェック  
		switch (compression) {
		case 0:	// BI_RGB
			break;
		case 3: // BI_BITFIELDS
		case 6: // BI_ALPHABITFIELDS
			{
				if (fread(mask, 12, 1, fp) != 1) {
					fprintf(stderr, "bitmap read mask error.: %s\n", filename);
					fclose(fp);
					return (-1);
				}

				// alphaは飛ばす 
				if (compression == 6) {
					fseek(fp, 4, SEEK_CUR);
				}
			}
			break;
		default:
			fprintf(stderr, "illegal compression.: %s, %d\n", filename, compression);
			fclose(fp);
			return (-1);
		}

		// パレットが0の時がある 
		if (!numClut && (bpp <= 8)) {
			numClut = (1 << bpp);
		}
	}

	// パレット 
	if (numClut) {
		u32 stride = 4;	// RGBQuad
		u32 colorMapSize = stride * numClut;
		u8 *colorMap = new u8[colorMapSize];	// XRGB

		// 読み込む 
		if (fread(colorMap, colorMapSize, 1, fp) != 1) {
			fprintf(stderr, "bitmap read clut error.: %s\n", filename);
			fclose(fp);
			delete[] colorMap;
			return (-1);
		}
		*clut = new Clut(colorMap, numClut, stride, CLUT_FORMAT_BGR);
	}

	// イメージ 
	// インデックスカラーは8bit、それ以外は24bitにしてしまう 
	// 4bitはbmpではパックされているが展開してbyteデータとして扱う。 
	{
		u8 *data = nullptr;
		u32 rowbytes = 0;
		u32 imageSize = 0;
		switch (bpp) {
		case 4:
		case 8:
			rowbytes = w;
			break;
		default:
			rowbytes = w * 3;
			break;
		}

		// メモリ確保 
		rowbytes = ALIGN(rowbytes, 4);
		imageSize = rowbytes * h;
		data = new u8[imageSize];

		// 読み込み 
		fseek(fp, imageTopAddr, SEEK_SET);
		{
			for (s32 y = h-1; y >= 0; y--) {
				u8 *p = &data[rowbytes * y];

				// 16bitだったら24bitにする 
				switch (bpp) {
				case 32:
					{
						for (s32 x = 0; x < w; x++) {
							u32 pixel;
							if (fread(&pixel, 4, 1, fp) != 1) {
								fprintf(stderr, "bitmap read 32bit image error.: %s\n", filename);
								fclose(fp);
								delete[] data;
								return (-1);
							}
	
							// 取り出す 
							u8 r = (pixel & 0xff0000) >> 16;
							u8 g = (pixel & 0x00ff00) >> 8;
							u8 b = (pixel & 0x0000ff) >> 0;

							// 24bitイメージ   
							p[0] = b;
							p[1] = g;
							p[2] = r;
							p += 3;
						}
					}
					break;
				case 16:
					{
						for (s32 x = 0; x < w; x++) {
							u16 pixel;
							if (fread(&pixel, 2, 1, fp) != 1) {
								fprintf(stderr, "bitmap read 16bit image error.: %s\n", filename);
								fclose(fp);
								delete[] data;
								return (-1);
							}
	
							// 取り出す 
							u8 r, g, b;
	
							// 565かどうか 
							if (mask[1] == 0x07e0) {
								r = (pixel & mask[0]) >> 11;
								g = (pixel & mask[1]) >> 5;
								b = pixel & mask[2];
							}
							else {
								r = (pixel & mask[0]) >> 10;
								g = (pixel & mask[1]) >> 5;
								b = pixel & mask[2];
							}

							// 24bitイメージ   
							p[0] = b;
							p[1] = g;
							p[2] = r;
							p += 3;
						}
					}
					break;
				case 4:
					{
						for (s32 x = 0; x < (w/2); x++) {
							u8 pixel;
							if (fread(&pixel, 1, 1, fp) != 1) {
								fprintf(stderr, "bitmap read 4bit image error.: %s\n", filename);
								fclose(fp);
								delete[] data;
								return (-1);
							}

							// ピクセルを取り出す 
							u8 p0 = (pixel & 0xf0) >> 4;
							u8 p1 = (pixel & 0x0f) >> 0;

							// 8bitイメージ 
							p[0] = p0;
							p[1] = p1;
							p += 2;
						}
					}
					break;
				default:
					{
						if (fread(p, rowbytes, 1, fp) != 1) {
							fprintf(stderr, "bitmap read image error.: %s\n", filename);
							fclose(fp);
							delete[] data;
							return (-1);
						}
					}
					break;
				}
			}
		}

		// インデックスカラーは8bit、それ以外は24bitに変換済 
		if (bpp <= 8) {
			bpp = 8;
			format = IMAGE_FORMAT_INDEX;
		}
		else {
			bpp = 24;
			format = IMAGE_FORMAT_BGR;
		}

		// 生成 
		*image = new Image(data, rowbytes, w, h, bpp, format);
	}
	fclose(fp);
	return (0);
}
