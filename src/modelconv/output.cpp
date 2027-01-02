//--------------------------------------------------------------------------------------------------
// File		: output.cpp
// Desc		: 変換した結果を書く
//--------------------------------------------------------------------------------------------------
#include "output.h"
#include "c62img.h"
#include <algorithm>
#include <array>
#include <math.h>
#include <stdio.h>

#define	LENGTH_ONE		(65536.0)		// ファイルの中の長さ。1m
#define	QUAT_ONE		(32767.0)
#define	NO_IMAGE		(0xffff)
#define	COUNT_MAX		(0xffff)
#define	HEAD_BYTES		(16)

static void Put16(std::vector<u8> *out, s32 v);
static void Put32(std::vector<u8> *out, s32 v);
static s32 Round(double v);
static bool WriteFile(const std::string &filename, const void *data, size_t size);
static bool PutJoints(std::vector<u8> *out, const Model &model);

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
// PutJoints
// Desc		: またがる三角形を書く
// Param	: 出力先
//			: モデル
// Return	: 多すぎて書けなければ false
//--------------------------------------------------------------------------------------------------
static bool PutJoints(std::vector<u8> *out, const Model &model)
{
	std::vector<std::array<s32, 3> > groups;			// 部品のボーン、付いているボーン、頂点の数
	for (const JOINTVERTEX &v : model.jointVertices) {
		if (groups.empty() || (groups.back()[0] != v.base) || (groups.back()[1] != v.bone)) {
			groups.push_back({ { v.base, v.bone, 0 } });
		}
		groups.back()[2]++;
	}
	s32 words = 0;
	for (const MODELPART &p : model.jointParts) {
		words += (s32)p.commands.size();
	}
	if ((words > COUNT_MAX) || (model.jointVertices.size() > COUNT_MAX)) {
		return (false);
	}
	Put16(out, (s32)model.jointVertices.size());
	Put16(out, (s32)groups.size());
	Put32(out, words);
	s32 offset = 0;
	for (const MODELPART &p : model.jointParts) {
		Put16(out, p.bone);
		Put16(out, p.material);
		Put32(out, offset);
		Put32(out, (s32)p.commands.size());
		offset += (s32)p.commands.size();
	}
	for (const auto &g : groups) {
		Put16(out, g[0]);
		Put16(out, g[1]);
		Put16(out, g[2]);
		Put16(out, 0);
	}
	for (const JOINTVERTEX &v : model.jointVertices) {
		for (s16 word : v.words) {
			Put16(out, word);
		}
	}
	for (const MODELPART &p : model.jointParts) {
		for (u16 word : p.commands) {
			Put16(out, word);
		}
	}
	for (const JOINTVERTEX &v : model.jointVertices) {
		Put16(out, (s32)v.places.size());
		for (s32 place : v.places) {
			Put16(out, place);
		}
	}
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

	// ボーンの名前。1つ目は空で、名前のないものが使う。長すぎて入らない名前も、空にする
	std::vector<u8> names(1, 0);
	std::vector<s32> nameAt;
	for (const MODELBONE &b : model.bones) {
		bool isOk = !b.name.empty() && (names.size() + b.name.size() < COUNT_MAX);
		nameAt.push_back(isOk ? (s32)names.size() : 0);
		if (isOk) {
			names.insert(names.end(), b.name.begin(), b.name.end());
			names.push_back(0);
		}
	}
	if ((names.size() & 1) != 0) {
		names.push_back(0);
	}

	std::vector<u8> body;
	Put32(&body, Round(model.unit * LENGTH_ONE));
	size_t nameTop = body.size();
	Put32(&body, 0);			// 名前の場所。後で入れる

	// ボーン
	for (size_t i = 0; i < model.bones.size(); i++) {
		const MODELBONE &b = model.bones[i];
		QUAT q = mtxToQuat(b.local);
		Put16(&body, b.parent);
		Put16(&body, nameAt[i]);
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

	if (!model.jointParts.empty()) {
		if ((body.size() & 2) != 0) {
			Put16(&body, 0);		// 4バイトの境目から始める
		}
		if (!PutJoints(&body, model)) {
			fprintf(stderr, "too many triangles are shared by two or more bones.\n");
			return (false);
		}
	}

	std::vector<u8> top;
	Put32(&top, (s32)body.size() + HEAD_BYTES);
	std::copy(top.begin(), top.end(), body.begin() + nameTop);
	body.insert(body.end(), names.begin(), names.end());

	std::vector<u8> file;
	Put16(&file, C62IMG_TYPE_AMDL);
	Put16(&file, 0);
	Put16(&file, (s32)model.bones.size());
	Put16(&file, (s32)model.materials.size());
	Put16(&file, (s32)model.parts.size());
	Put16(&file, (s32)model.jointParts.size());
	Put32(&file, (s32)body.size());
	file.insert(file.end(), body.begin(), body.end());
	return (WriteFile(base + ".amdl", file.data(), file.size()));
}
//--------------------------------------------------------------------------------------------------
// outputMotion
// Desc		: 動きを書く。形は README_jp.md の「.amot」
// Param	: 動き
//			: ファイル名
// Return	: 書ければ true
//--------------------------------------------------------------------------------------------------
bool outputMotion(const Motion &motion, const std::string &filename)
{
	size_t rotateCount = 0;
	size_t moveCount = 0;
	std::vector<u8> index, rotates, moves;
	auto rate = [](s32 now, s32 next) {			// 次のキーまでの長さの、逆数
		return ((next > now) ? Round(32768.0 / (next - now)) : 0);
	};
	for (const MOTIONTRACK &t : motion.tracks) {
		Put16(&index, t.bone);
		Put16(&index, (s32)t.rotates.size());
		Put16(&index, (s32)t.moves.size());
		Put16(&index, 0);
		Put32(&index, (s32)rotateCount);
		Put32(&index, (s32)moveCount);
		for (size_t i = 0; i < t.rotates.size(); i++) {
			s32 now = t.rotates[i].time;
			Put16(&rotates, now);
			Put16(&rotates, rate(now, (i + 1 < t.rotates.size()) ? t.rotates[i + 1].time : now));
			for (s32 j = 0; j < 4; j++) {
				Put16(&rotates, t.rotates[i].q[j]);
			}
		}
		for (size_t i = 0; i < t.moves.size(); i++) {
			s32 now = t.moves[i].time;
			Put16(&moves, now);
			Put16(&moves, rate(now, (i + 1 < t.moves.size()) ? t.moves[i + 1].time : now));
			for (s32 j = 0; j < 3; j++) {
				Put32(&moves, t.moves[i].t[j]);
			}
		}
		rotateCount += t.rotates.size();
		moveCount += t.moves.size();
	}
	// 位置のキーは4バイトの数なので、4の倍数の所から始める
	if ((rotates.size() & 2) != 0) {
		Put16(&rotates, 0);
	}

	std::vector<u8> file;
	Put16(&file, C62IMG_TYPE_AMOT);
	Put16(&file, 0);
	Put16(&file, (s32)motion.tracks.size());
	Put16(&file, motion.length);
	Put32(&file, (s32)rotateCount);
	Put32(&file, (s32)(index.size() + rotates.size() + moves.size()));
	file.insert(file.end(), index.begin(), index.end());
	file.insert(file.end(), rotates.begin(), rotates.end());
	file.insert(file.end(), moves.begin(), moves.end());
	return (WriteFile(filename, file.data(), file.size()));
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
