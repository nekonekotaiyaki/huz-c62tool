//--------------------------------------------------------------------------------------------------
// File		: output.cpp
// Desc		: 変換した結果を書く
//--------------------------------------------------------------------------------------------------
#include "output.h"
#include "c62img.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>

#define	LENGTH_ONE		(65536.0)		// ファイルの中の長さ。1m
#define	QUAT_ONE		(32767.0)
#define	NO_IMAGE		(0xffff)
#define	COUNT_MAX		(0xffff)

static void Put16(std::vector<u8> *out, s32 v);
static void Put32(std::vector<u8> *out, s32 v);
static s32 Round(double v);
static bool WriteFile(const std::string &filename, const void *data, size_t size);

//--------------------------------------------------------------------------------------------------
// Put16
// Desc		: 2バイトの数を足す。下の桁が先
// Param	: 足す先
//			: 数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Put16(std::vector<u8> *out, s32 v)
{
	out->push_back((u8)v);
	out->push_back((u8)(v >> 8));
}
//--------------------------------------------------------------------------------------------------
// Put32
// Desc		: 4バイトの数を足す。下の桁が先
// Param	: 足す先
//			: 数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Put32(std::vector<u8> *out, s32 v)
{
	Put16(out, v);
	Put16(out, v >> 16);
}
//--------------------------------------------------------------------------------------------------
// Round
// Desc		: 四捨五入
// Param	: 数
// Return	: 整数
//--------------------------------------------------------------------------------------------------
static s32 Round(double v)
{
	return ((s32)floor(std::max(-2147483647.0, std::min(2147483647.0, v)) + 0.5));
}
//--------------------------------------------------------------------------------------------------
// WriteFile
// Desc		: ファイルに書く
// Param	: ファイル名
//			: 中身
//			: バイト数
// Return	: 書ければ true
//--------------------------------------------------------------------------------------------------
static bool WriteFile(const std::string &filename, const void *data, size_t size)
{
	FILE *fp = fopen(filename.c_str(), "wb");
	if (!fp) {
		fprintf(stderr, "cannot open file: %s\n", filename.c_str());
		return (false);
	}
	bool isOk = (fwrite(data, 1, size, fp) == size);
	isOk = (fclose(fp) == 0) && isOk;
	if (!isOk) {
		fprintf(stderr, "cannot write file: %s\n", filename.c_str());
		return (false);
	}
	printf("%s\n", filename.c_str());
	return (true);
}
//--------------------------------------------------------------------------------------------------
// outputModel
// Desc		: モデルを書く。形は README_jp.md の「.amdl」
// Param	: モデル
//			: 出力する名前（拡張子なし）
// Return	: 書ければ true
//--------------------------------------------------------------------------------------------------
bool outputModel(const Model &model, const std::string &base)
{
	if ((model.bones.size() > COUNT_MAX) || (model.materials.size() > COUNT_MAX) || (model.parts.size() > COUNT_MAX)) {
		fprintf(stderr, "model is too large.\n");
		return (false);
	}

	std::vector<u8> body;
	Put32(&body, Round(model.unit * LENGTH_ONE));
	Put32(&body, 0);

	// ボーン
	for (const MODELBONE &b : model.bones) {
		QUAT q = mtxToQuat(b.local);
		Put16(&body, b.parent);
		Put16(&body, 0);
		for (double v : { q.x, q.y, q.z, q.w }) {
			Put16(&body, Round(v * QUAT_ONE));
		}
		for (double v : b.local.t) {
			Put32(&body, Round(v * LENGTH_ONE));
		}
	}

	// 材質
	for (const MODELMATERIAL &m : model.materials) {
		Put16(&body, (m.image >= 0) ? m.image : NO_IMAGE);
		Put16(&body, 0);
		for (double v : m.color) {
			body.push_back((u8)Round(std::max(0.0, std::min(1.0, v)) * 255.0));
		}
	}

	// 部品の目次と、コマンドの列
	s32 offset = 0;
	for (const MODELPART &p : model.parts) {
		Put16(&body, p.bone);
		Put16(&body, p.material);
		Put32(&body, offset);
		Put32(&body, (s32)p.commands.size());
		offset += (s32)p.commands.size();
	}
	for (const MODELPART &p : model.parts) {
		for (u16 word : p.commands) {
			Put16(&body, word);
		}
	}

	std::vector<u8> file;
	Put16(&file, C62IMG_TYPE_AMDL);
	Put16(&file, 0);
	Put16(&file, (s32)model.bones.size());
	Put16(&file, (s32)model.materials.size());
	Put16(&file, (s32)model.parts.size());
	Put16(&file, 0);
	Put32(&file, (s32)body.size());
	file.insert(file.end(), body.begin(), body.end());
	return (WriteFile(base + ".amdl", file.data(), file.size()));
}
//--------------------------------------------------------------------------------------------------
// outputImages
// Desc		: 中に入っていた絵を、そのまま取り出す。名前は番号にする（材質が、番号で指しているため）
// Param	: 読んだ glTF
//			: 出力する名前（拡張子なし）
// Return	: 書ければ true
//--------------------------------------------------------------------------------------------------
bool outputImages(const Glb &glb, const std::string &base)
{
	for (size_t i = 0; i < glb.images.size(); i++) {
		const GLBIMAGE &image = glb.images[i];
		if (!WriteFile(base + "_" + std::to_string(i) + image.ext, image.data.data(), image.data.size())) {
			return (false);
		}
	}
	return (true);
}
