//--------------------------------------------------------------------------------------------------
// File		: glb.cpp
// Desc		: glTF（.glb）を読む
//--------------------------------------------------------------------------------------------------
#include "glb.h"
#include <stdio.h>
#include <string.h>

#define	GLB_MAGIC		(0x46546c67)		// "glTF"
#define	GLB_JSON		(0x4e4f534a)
#define	GLB_BIN			(0x004e4942)
#define	GLB_HEAD		(12)
#define	GLB_CHUNK_HEAD	(8)

// 数の型
#define	TYPE_S8			(5120)
#define	TYPE_U8			(5121)
#define	TYPE_S16		(5122)
#define	TYPE_U16		(5123)
#define	TYPE_U32		(5125)
#define	TYPE_FLOAT		(5126)

#define	JOINT_MAX		(65536)				// ボーンの番号の上限

// 図形の種類
#define	MODE_TRIANGLES	(4)
#define	MODE_STRIP		(5)
#define	MODE_FAN		(6)

static u32 Get32(const u8 *p);
static void GetImageSize(GLBIMAGE *image);
static void SampleChannel(double *out, const GLBCHANNEL &c, double time);

//--------------------------------------------------------------------------------------------------
// Get32
// Desc		: 4バイトの数を読む
// Param	: 場所
// Return	: 数
//--------------------------------------------------------------------------------------------------
static u32 Get32(const u8 *p)
{
	return ((u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24));
}
//--------------------------------------------------------------------------------------------------
// GetImageSize
// Desc		: PNG と JPEG の、見出しから大きさを取る
// Param	: 絵。分からなければ、大きさは 0
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void GetImageSize(GLBIMAGE *image)
{
	const std::vector<u8> &d = image->data;
	image->width = 0;
	image->height = 0;
	if ((d.size() >= 24) && (memcmp(d.data(), "\x89PNG", 4) == 0)) {
		image->ext = ".png";
		image->width = (d[18] << 8) | d[19];
		image->height = (d[22] << 8) | d[23];
		return;
	}
	if ((d.size() >= 4) && (d[0] == 0xff) && (d[1] == 0xd8)) {
		image->ext = ".jpg";
		size_t p = 2;
		while ((p + 9 < d.size()) && (d[p] == 0xff)) {
			u8 marker = d[p + 1];
			bool isFrame = (marker >= 0xc0) && (marker <= 0xcf) && (marker != 0xc4) && (marker != 0xc8) && (marker != 0xcc);
			if (isFrame) {
				image->height = (d[p + 5] << 8) | d[p + 6];
				image->width = (d[p + 7] << 8) | d[p + 8];
				return;
			}
			p += 2 + ((d[p + 2] << 8) | d[p + 3]);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// load
// Desc		: ファイルを読む
// Param	: ファイル名
// Return	: 読めれば true。読めないときは、理由を出す
//--------------------------------------------------------------------------------------------------
bool Glb::load(const char *filename)
{
	FILE *fp = fopen(filename, "rb");
	if (!fp) {
		fprintf(stderr, "cannot open file: %s\n", filename);
		return (false);
	}
	std::vector<u8> data;
	u8 buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) {
		data.insert(data.end(), buf, buf + n);
	}
	fclose(fp);

	if ((data.size() < GLB_HEAD) || (Get32(&data[0]) != GLB_MAGIC) || (Get32(&data[4]) != 2)) {
		fprintf(stderr, "not a glTF 2.0 binary (.glb): %s\n", filename);
		return (false);
	}

	// JSON と、データの2つが並んでいる
	bool hasJson = false;
	size_t p = GLB_HEAD;
	while (p + GLB_CHUNK_HEAD <= data.size()) {
		size_t size = Get32(&data[p]);
		u32 type = Get32(&data[p + 4]);
		p += GLB_CHUNK_HEAD;
		if (size > data.size() - p) {
			fprintf(stderr, "file is broken: %s\n", filename);
			return (false);
		}
		if ((type == GLB_JSON) && !hasJson) {
			hasJson = Json::parse(&mJson, (const char*)data.data() + p, size);
		}
		else if ((type == GLB_BIN) && mBin.empty()) {
			mBin.assign(data.begin() + p, data.begin() + p + size);
		}
		p += size;
	}
	if (!hasJson) {
		fprintf(stderr, "cannot read JSON: %s\n", filename);
		return (false);
	}

	// 圧縮などの、知らない拡張が必須なら、読めない
	const Json &required = mJson["extensionsRequired"];
	if (required.size() > 0) {
		fprintf(stderr, "not supported extension: %s (turn off compression when you export)\n", required[0].string().c_str());
		return (false);
	}
	return (LoadNodes() && LoadImages() && LoadMaterials() && LoadMeshes() && LoadSkins() && LoadAnimations());
}
//--------------------------------------------------------------------------------------------------
// ReadAccessor
// Desc		: 数の並びを読む。整数で入っている割合（normalized）は、小数に直す
// Param	: 出力先。components 個ずつ並ぶ
//			: アクセサの番号
//			: 1つあたりの数
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Glb::ReadAccessor(std::vector<double> *out, s32 index, s32 components)
{
	static const struct {
		const char	*name;
		s32			count;
	} types[] = {
		{ "SCALAR", 1 }, { "VEC2", 2 }, { "VEC3", 3 }, { "VEC4", 4 }, { "MAT4", 16 },
	};
	const Json &acc = mJson["accessors"][(size_t)index];
	s32 have = 0;
	for (const auto &t : types) {
		if (acc["type"].string() == t.name) {
			have = t.count;
		}
	}
	s32 type = acc["componentType"].integer();
	s32 size = ((type == TYPE_U32) || (type == TYPE_FLOAT)) ? 4 : (((type == TYPE_S16) || (type == TYPE_U16)) ? 2 : 1);
	s32 count = acc["count"].integer(0);
	if ((index < 0) || (have < components) || (count < 0) || (type < TYPE_S8) || (type > TYPE_FLOAT) || acc.has("sparse") || !acc.has("bufferView")) {
		fprintf(stderr, "not supported accessor: %d\n", index);
		return (false);
	}

	const Json &view = mJson["bufferViews"][(size_t)acc["bufferView"].integer()];
	double stride = view["byteStride"].integer(size * have);
	double top = (double)view["byteOffset"].integer(0) + acc["byteOffset"].integer(0);
	double last = top + stride * (count - 1) + size * have;
	if ((view["buffer"].integer() != 0) || (top < 0) || (stride < size * have) || ((count > 0) && (last > (double)mBin.size()))) {
		fprintf(stderr, "accessor is out of range: %d\n", index);
		return (false);
	}

	bool isRate = acc["normalized"].boolean();
	out->resize((size_t)count * components);
	for (s32 i = 0; i < count; i++) {
		const u8 *p = mBin.data() + (size_t)(top + stride * i);
		for (s32 j = 0; j < components; j++, p += size) {
			double v = 0.0;
			double one = 1.0;
			switch (type) {
			case TYPE_S8:	v = (s8)p[0]; one = 127.0; break;
			case TYPE_U8:	v = p[0]; one = 255.0; break;
			case TYPE_S16:	v = (s16)(p[0] | (p[1] << 8)); one = 32767.0; break;
			case TYPE_U16:	v = p[0] | (p[1] << 8); one = 65535.0; break;
			case TYPE_U32:	v = Get32(p); break;
			case TYPE_FLOAT: {
				u32 bits = Get32(p);
				float f;
				memcpy(&f, &bits, sizeof(f));
				v = isfinite(f) ? f : 0.0;
				break;
			}
			}
			(*out)[(size_t)i * components + j] = isRate ? (v / one) : v;
		}
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// CalcWorld
// Desc		: ノードの、親から順に掛けた行列を求める
// Param	: ノードの番号
//			: 済んだかどうか（0=まだ、1=計算中、2=済み）
// Return	: 輪になっていなければ true
//--------------------------------------------------------------------------------------------------
bool Glb::CalcWorld(s32 index, std::vector<u8> *state)
{
	if ((*state)[index] == 2) {
		return (true);
	}
	if ((*state)[index] == 1) {
		fprintf(stderr, "node hierarchy is broken.\n");
		return (false);
	}
	(*state)[index] = 1;
	GLBNODE *node = &nodes[index];
	node->world = node->local;
	if (node->parent >= 0) {
		if (!CalcWorld(node->parent, state)) {
			return (false);
		}
		node->world = mtxMultiply(nodes[node->parent].world, node->local);
	}
	(*state)[index] = 2;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// LoadNodes
// Desc		: ノード（親子の木）を読む
// Param	: なし
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Glb::LoadNodes()
{
	const Json &list = mJson["nodes"];
	nodes.resize(list.size());
	for (size_t i = 0; i < list.size(); i++) {
		nodes[i].parent = -1;
	}
	for (size_t i = 0; i < list.size(); i++) {
		const Json &src = list[i];
		GLBNODE *node = &nodes[i];
		node->name = src["name"].string();
		node->mesh = src["mesh"].integer();
		node->skin = src["skin"].integer();
		mIsMatrix.push_back(src.has("matrix") ? 1 : 0);
		if (src.has("matrix")) {
			const Json &m = src["matrix"];
			for (size_t r = 0; r < 3; r++) {
				for (size_t c = 0; c < 3; c++) {
					node->local.m[r][c] = m[c * 4 + r].number();
				}
				node->local.t[r] = m[12 + r].number();
			}
		}
		else {
			const Json &t = src["translation"];
			const Json &r = src["rotation"];
			const Json &s = src["scale"];
			node->translation = { t[0].number(0), t[1].number(0), t[2].number(0) };
			node->rotation = { r[0].number(0), r[1].number(0), r[2].number(0), r[3].number(1) };
			node->scale = { s[0].number(1), s[1].number(1), s[2].number(1) };
			node->local = mtxFromTRS(node->translation, node->rotation, node->scale);
		}
		const Json &children = src["children"];
		for (size_t j = 0; j < children.size(); j++) {
			s32 child = children[j].integer();
			if ((child < 0) || (child >= (s32)nodes.size())) {
				fprintf(stderr, "node hierarchy is broken.\n");
				return (false);
			}
			nodes[child].parent = (s32)i;
		}
	}
	return (CalcWorldAll());
}
//--------------------------------------------------------------------------------------------------
// CalcWorldAll
// Desc		: 全部のノードの、親から順に掛けた行列を求める
// Param	: なし
// Return	: 輪になっていなければ true
//--------------------------------------------------------------------------------------------------
bool Glb::CalcWorldAll()
{
	std::vector<u8> state(nodes.size(), 0);
	for (size_t i = 0; i < nodes.size(); i++) {
		if (!CalcWorld((s32)i, &state)) {
			return (false);
		}
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// LoadAnimations
// Desc		: 動きを読む。形だけで変わる動き（モーフ）は、読まない
// Param	: なし
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Glb::LoadAnimations()
{
	static const struct {
		const char	*name;
		s32			path;
		s32			components;
	} paths[] = {
		{ "translation", GLBPATH_TRANSLATION, 3 }, { "rotation", GLBPATH_ROTATION, 4 }, { "scale", GLBPATH_SCALE, 3 },
	};
	const Json &list = mJson["animations"];
	for (size_t i = 0; i < list.size(); i++) {
		GLBANIMATION animation;
		animation.name = list[i]["name"].string();
		animation.length = 0.0;
		const Json &channels = list[i]["channels"];
		for (size_t j = 0; j < channels.size(); j++) {
			const Json &target = channels[j]["target"];
			const Json &sampler = list[i]["samplers"][(size_t)channels[j]["sampler"].integer()];
			for (const auto &p : paths) {
				if (target["path"].string() != p.name) {
					continue;
				}
				GLBCHANNEL c;
				c.node = target["node"].integer();
				c.path = (GLBPATH)p.path;
				c.curve = GLBCURVE_LINEAR;
				if (sampler["interpolation"].string() == "STEP") {
					c.curve = GLBCURVE_STEP;
				}
				else if (sampler["interpolation"].string() == "CUBICSPLINE") {
					c.curve = GLBCURVE_CUBIC;
				}
				bool isOk = ReadAccessor(&c.times, sampler["input"].integer(), 1) && ReadAccessor(&c.values, sampler["output"].integer(), p.components);
				size_t need = c.times.size() * p.components * ((c.curve == GLBCURVE_CUBIC) ? 3 : 1);
				isOk = isOk && !c.times.empty() && (c.values.size() == need) && (c.node >= 0) && (c.node < (s32)nodes.size());
				for (size_t k = 0; isOk && (k < c.times.size()); k++) {
					isOk = (c.times[k] >= ((k > 0) ? c.times[k - 1] : 0.0));
				}
				if (!isOk) {
					fprintf(stderr, "animation is broken: %s\n", animation.name.c_str());
					return (false);
				}
				if (c.times.back() > animation.length) {
					animation.length = c.times.back();
				}
				animation.channels.push_back(c);
			}
		}
		animations.push_back(animation);
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// SampleChannel
// Desc		: 動きの、ある時刻の値を求める
// Param	: 出力先（3つか4つ）
//			: 動き
//			: 秒
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SampleChannel(double *out, const GLBCHANNEL &c, double time)
{
	const size_t n = (c.path == GLBPATH_ROTATION) ? 4 : 3;
	const size_t stride = n * ((c.curve == GLBCURVE_CUBIC) ? 3 : 1);
	const size_t skip = (c.curve == GLBCURVE_CUBIC) ? n : 0;
	size_t next = 0;
	while ((next < c.times.size()) && (c.times[next] <= time)) {
		next++;
	}
	size_t now = (next > 0) ? (next - 1) : 0;
	const double *a = &c.values[now * stride + skip];
	for (size_t i = 0; i < n; i++) {
		out[i] = a[i];
	}
	if ((next == 0) || (next >= c.times.size()) || (c.curve == GLBCURVE_STEP)) {
		return;			// 最初のキーより前と、最後のキーより後ろは、そのキーのまま
	}
	const double *b = &c.values[next * stride + skip];
	double length = c.times[next] - c.times[now];
	double t = (time - c.times[now]) / length;
	if (c.curve == GLBCURVE_CUBIC) {
		for (size_t i = 0; i < n; i++) {
			double leave = a[n + i] * length;			// a から出る傾き
			double enter = (b - n)[i] * length;			// b に入る傾き
			out[i] = (2 * t * t * t - 3 * t * t + 1) * a[i] + (t * t * t - 2 * t * t + t) * leave
				+ (-2 * t * t * t + 3 * t * t) * b[i] + (t * t * t - t * t) * enter;
		}
	}
	else if (c.path == GLBPATH_ROTATION) {
		QUAT q = quatSlerp({ a[0], a[1], a[2], a[3] }, { b[0], b[1], b[2], b[3] }, t);
		out[0] = q.x;
		out[1] = q.y;
		out[2] = q.z;
		out[3] = q.w;
	}
	else {
		for (size_t i = 0; i < n; i++) {
			out[i] = a[i] + (b[i] - a[i]) * t;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// pose
// Desc		: 動きの、ある時刻の姿勢を求めて、ノードの world に入れる。動いていないノードは、休みの姿勢になる
// Param	: 動き
//			: 秒
// Return	: 求まれば true
//--------------------------------------------------------------------------------------------------
bool Glb::pose(const GLBANIMATION &animation, double time)
{
	struct TRS {
		VEC3	translation;
		QUAT	rotation;
		VEC3	scale;
	};
	std::vector<TRS> now;
	for (const GLBNODE &node : nodes) {
		now.push_back({ node.translation, node.rotation, node.scale });
	}
	std::vector<u8> isMoved(nodes.size(), 0);
	for (const GLBCHANNEL &c : animation.channels) {
		double v[4];
		SampleChannel(v, c, time);
		isMoved[c.node] = 1;
		if (c.path == GLBPATH_ROTATION) {
			now[c.node].rotation = { v[0], v[1], v[2], v[3] };
		}
		else if (c.path == GLBPATH_TRANSLATION) {
			now[c.node].translation = { v[0], v[1], v[2] };
		}
		else {
			now[c.node].scale = { v[0], v[1], v[2] };
		}
	}
	for (size_t i = 0; i < nodes.size(); i++) {
		if (!mIsMatrix[i]) {
			nodes[i].local = isMoved[i] ? mtxFromTRS(now[i].translation, now[i].rotation, now[i].scale)
				: mtxFromTRS(nodes[i].translation, nodes[i].rotation, nodes[i].scale);
		}
	}
	return (CalcWorldAll());
}
//--------------------------------------------------------------------------------------------------
// LoadImages
// Desc		: 中に入っている絵を取り出す
// Param	: なし
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Glb::LoadImages()
{
	const Json &list = mJson["images"];
	images.resize(list.size());
	for (size_t i = 0; i < list.size(); i++) {
		const Json &view = mJson["bufferViews"][(size_t)list[i]["bufferView"].integer()];
		double top = view["byteOffset"].integer(0);
		double size = view["byteLength"].integer(0);
		if (!list[i].has("bufferView") || (top < 0) || (size <= 0) || (top + size > (double)mBin.size())) {
			fprintf(stderr, "image is not in the file: %s\n", list[i]["uri"].string().c_str());
			return (false);
		}
		images[i].name = list[i]["name"].string();
		images[i].data.assign(mBin.begin() + (size_t)top, mBin.begin() + (size_t)(top + size));
		GetImageSize(&images[i]);
		if (images[i].width == 0) {
			fprintf(stderr, "image must be PNG or JPEG: %s\n", images[i].name.c_str());
			return (false);
		}
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// LoadMaterials
// Desc		: 材質を読む。使うのは、基本の色と、その絵だけ
// Param	: なし
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Glb::LoadMaterials()
{
	const Json &list = mJson["materials"];
	for (size_t i = 0; i < list.size(); i++) {
		const Json &pbr = list[i]["pbrMetallicRoughness"];
		GLBMATERIAL m;
		m.name = list[i]["name"].string();
		for (size_t j = 0; j < 4; j++) {
			m.color[j] = pbr["baseColorFactor"][j].number(1.0);
		}
		m.image = -1;
		s32 texture = pbr["baseColorTexture"]["index"].integer();
		if (texture >= 0) {
			m.image = mJson["textures"][(size_t)texture]["source"].integer();
			if (m.image >= (s32)images.size()) {
				m.image = -1;
			}
		}
		materials.push_back(m);
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// LoadPrimitive
// Desc		: 三角形の集まりを1つ読む
// Param	: 出力先
//			: JSON の中身
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Glb::LoadPrimitive(GLBPRIMITIVE *out, const Json &prim)
{
	const Json &at = prim["attributes"];
	std::vector<double> pos, nor, uv, joints, weights, index;
	if (!ReadAccessor(&pos, at["POSITION"].integer(), 3)) {
		return (false);
	}
	size_t count = pos.size() / 3;
	bool isOk = true;
	if (at.has("NORMAL")) {
		isOk = isOk && ReadAccessor(&nor, at["NORMAL"].integer(), 3) && (nor.size() == count * 3);
	}
	out->hasUV = at.has("TEXCOORD_0");
	if (out->hasUV) {
		isOk = isOk && ReadAccessor(&uv, at["TEXCOORD_0"].integer(), 2) && (uv.size() == count * 2);
	}
	bool hasBone = at.has("JOINTS_0") && at.has("WEIGHTS_0");
	if (hasBone) {
		isOk = isOk && ReadAccessor(&joints, at["JOINTS_0"].integer(), 4) && (joints.size() == count * 4)
			&& ReadAccessor(&weights, at["WEIGHTS_0"].integer(), 4) && (weights.size() == count * 4);
	}
	if (prim.has("indices")) {
		isOk = isOk && ReadAccessor(&index, prim["indices"].integer(), 1);
	}
	else {
		for (size_t i = 0; i < count; i++) {
			index.push_back((double)i);
		}
	}
	for (double v : index) {
		isOk = isOk && (v >= 0.0) && (v < (double)count);
	}
	for (double v : joints) {
		isOk = isOk && (v >= 0.0) && (v < JOINT_MAX);
	}
	if (!isOk) {
		fprintf(stderr, "mesh is broken.\n");
		return (false);
	}

	out->material = prim["material"].integer();
	out->vertices.resize(count);
	for (size_t i = 0; i < count; i++) {
		GLBVERTEX *v = &out->vertices[i];
		v->pos = { pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2] };
		v->nor = nor.empty() ? VEC3 { 0, 0, 0 } : VEC3 { nor[i * 3], nor[i * 3 + 1], nor[i * 3 + 2] };
		v->uv[0] = out->hasUV ? uv[i * 2] : 0.0;
		v->uv[1] = out->hasUV ? uv[i * 2 + 1] : 0.0;
		for (s32 j = 0; j < GLB_WEIGHTS; j++) {
			v->joints[j] = hasBone ? (s32)joints[i * 4 + j] : 0;
			v->weights[j] = hasBone ? weights[i * 4 + j] : 0.0;
		}
	}

	// 帯や扇で入っていても、いったん1枚ずつにばらす
	s32 mode = prim["mode"].integer(MODE_TRIANGLES);
	if (mode == MODE_TRIANGLES) {
		for (size_t i = 0; i + 2 < index.size(); i += 3) {
			out->indices.insert(out->indices.end(), { (u32)index[i], (u32)index[i + 1], (u32)index[i + 2] });
		}
	}
	else if ((mode == MODE_STRIP) || (mode == MODE_FAN)) {
		for (size_t i = 0; i + 2 < index.size(); i++) {
			u32 a = (u32)index[(mode == MODE_FAN) ? 0 : (i + (i & 1))];
			u32 b = (u32)index[(mode == MODE_FAN) ? (i + 1) : (i + 1 - (i & 1))];
			out->indices.insert(out->indices.end(), { a, b, (u32)index[i + 2] });
		}
	}
	return (true);			// 点と線は、三角形が 0 枚になる
}
//--------------------------------------------------------------------------------------------------
// LoadMeshes
// Desc		: 形を読む
// Param	: なし
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Glb::LoadMeshes()
{
	const Json &list = mJson["meshes"];
	meshes.resize(list.size());
	for (size_t i = 0; i < list.size(); i++) {
		const Json &prims = list[i]["primitives"];
		meshes[i].primitives.resize(prims.size());
		for (size_t j = 0; j < prims.size(); j++) {
			if (!LoadPrimitive(&meshes[i].primitives[j], prims[j])) {
				return (false);
			}
		}
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// LoadSkins
// Desc		: スキン（形とボーンの結び付き）を読む
// Param	: なし
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Glb::LoadSkins()
{
	const Json &list = mJson["skins"];
	skins.resize(list.size());
	for (size_t i = 0; i < list.size(); i++) {
		const Json &joints = list[i]["joints"];
		std::vector<double> m;
		if (list[i].has("inverseBindMatrices") && !ReadAccessor(&m, list[i]["inverseBindMatrices"].integer(), 16)) {
			return (false);
		}
		for (size_t j = 0; j < joints.size(); j++) {
			s32 node = joints[j].integer();
			if ((node < 0) || (node >= (s32)nodes.size())) {
				fprintf(stderr, "skin is broken.\n");
				return (false);
			}
			MTX bind = mtxIdentity();
			if (m.size() >= (j + 1) * 16) {
				for (size_t r = 0; r < 3; r++) {
					for (size_t c = 0; c < 3; c++) {
						bind.m[r][c] = m[j * 16 + c * 4 + r];
					}
					bind.t[r] = m[j * 16 + 12 + r];
				}
			}
			skins[i].joints.push_back(node);
			skins[i].inverseBind.push_back(bind);
		}
	}
	return (true);
}
