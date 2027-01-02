//--------------------------------------------------------------------------------------------------
// File		: model.cpp
// Desc		: モデルを、HuC6273 で描ける形に組み直す
//			: HuC6273 は、帯の途中で行列を替えられない。だから、三角形を、一番強く引かれているボーンに1枚ずつ振り分けて、ボーンごとの部品に切り分ける（ウェイトは 1.0 になる）
//--------------------------------------------------------------------------------------------------
#include "model.h"
#include "strip.h"
#include <algorithm>
#include <array>
#include <map>
#include <stdio.h>

// HuC6273 のコマンド。先頭の語の下8ビットは、データのワード数 + 1
#define	CMD_TRIANGLE_STRIP	(0x1000)
#define	VERTEX_T_N			(0x0500)		// [u v x y z nx ny nz]
#define	VERTEX_D_N			(0x0900)		// [x y z nx ny nz]
#define	WORDS_T_N			(8)
#define	WORDS_D_N			(6)
#define	COMMAND_WORDS		(254)			// 1つのコマンドの、データの上限
#define	PART_WORDS			(32768)			// 1つの部品の上限。テクスチャのメモリの1バンク（64KB）
#define	FIXED_ONE			(32767.0)		// 1.0
#define	UV_MAX				(255)
#define	UV_SLACK			(0.001)			// UV の計算のずれ。これくらいなら、0 と見なす

typedef std::array<s16, WORDS_T_N>	WORDS;		// チップに送る形の頂点。足りないところは 0

static s16 ToFixed(double v);

//--------------------------------------------------------------------------------------------------
// ToFixed
// Desc		: 小数を、1.0.15 の固定小数点にする
// Param	: -1〜1
// Return	: 固定小数点
//--------------------------------------------------------------------------------------------------
static s16 ToFixed(double v)
{
	double r = floor(v * FIXED_ONE + 0.5);
	return ((s16)std::max(-FIXED_ONE, std::min(FIXED_ONE, r)));
}
//--------------------------------------------------------------------------------------------------
// build
// Desc		: 組み直す
// Param	: 読んだ glTF
// Return	: 描くものがあれば true
//--------------------------------------------------------------------------------------------------
bool Model::build(const Glb &glb)
{
	stat = {};
	BuildBones(glb);
	BuildGroups(glb);
	if (mGroups.empty()) {
		fprintf(stderr, "no triangle is found.\n");
		return (false);
	}

	CalcReach();

	// 座標の 1.0 の長さ。ボーンから一番遠い頂点が、ちょうど収まるようにする
	unit = 0.0;
	for (const GROUP &g : mGroups) {
		MTX inverse = mtxInverse(bones[g.bone].world);
		for (const VERTEX &v : g.vertices) {
			VEC3 p = mtxPoint(inverse, v.pos);
			unit = std::max(unit, std::max(fabs(p.x), std::max(fabs(p.y), fabs(p.z))));
		}
	}
	if (unit <= 0.0) {
		unit = 1.0;
	}
	for (const GROUP &g : mGroups) {
		BuildPart(glb, g);
	}
	return (!parts.empty());
}
//--------------------------------------------------------------------------------------------------
// BuildBones
// Desc		: スキンのボーンと、形を直に持つノードを、ボーンにする。親が先に来るように並べる
// Param	: 読んだ glTF
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::BuildBones(const Glb &glb)
{
	std::vector<u8> isBone(glb.nodes.size(), 0);
	for (const GLBSKIN &skin : glb.skins) {
		for (s32 node : skin.joints) {
			isBone[node] = 1;
		}
	}
	for (size_t i = 0; i < glb.nodes.size(); i++) {
		const GLBNODE &node = glb.nodes[i];
		if ((node.mesh >= 0) && ((node.skin < 0) || (node.skin >= (s32)glb.skins.size()))) {
			isBone[i] = 1;
		}
	}

	mBoneOf.assign(glb.nodes.size(), -1);
	bool isMoved = true;
	while (isMoved) {
		isMoved = false;
		for (size_t i = 0; i < glb.nodes.size(); i++) {
			if (!isBone[i] || (mBoneOf[i] >= 0)) {
				continue;
			}
			// 一番近い、ボーンの先祖。間にある、ただのノードは、とばす
			s32 parent = glb.nodes[i].parent;
			while ((parent >= 0) && !isBone[parent]) {
				parent = glb.nodes[parent].parent;
			}
			if ((parent >= 0) && (mBoneOf[parent] < 0)) {
				continue;
			}
			MODELBONE bone;
			bone.reach = 0.0;
			bone.name = glb.nodes[i].name;
			bone.parent = (parent >= 0) ? mBoneOf[parent] : -1;
			bone.world = mtxOrthonormal(glb.nodes[i].world);		// 拡大は、頂点のほうに入れてしまう
			bone.local = (parent >= 0) ? mtxMultiply(mtxInverse(bones[bone.parent].world), bone.world) : bone.world;
			mBoneOf[i] = (s32)bones.size();
			bones.push_back(bone);
			isMoved = true;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// BuildGroups
// Desc		: 三角形を、ボーンと材質ごとに分ける
// Param	: 読んだ glTF
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::BuildGroups(const Glb &glb)
{
	for (const GLBMATERIAL &src : glb.materials) {
		MODELMATERIAL m;
		m.name = src.name;
		m.image = src.image;
		std::copy(src.color, src.color + 4, m.color);
		materials.push_back(m);
	}
	for (size_t i = 0; i < glb.nodes.size(); i++) {
		const GLBNODE &node = glb.nodes[i];
		if ((node.mesh < 0) || (node.mesh >= (s32)glb.meshes.size())) {
			continue;
		}
		for (const GLBPRIMITIVE &prim : glb.meshes[node.mesh].primitives) {
			AddPrimitive(glb, node, prim, (s32)i);
		}
	}
	std::stable_sort(mGroups.begin(), mGroups.end(), [](const GROUP &a, const GROUP &b) {
		return ((a.bone != b.bone) ? (a.bone < b.bone) : (a.material < b.material));
	});
}
//--------------------------------------------------------------------------------------------------
// AddPrimitive
// Desc		: 三角形の集まりを、休みの姿勢に動かしてから、ボーンに振り分ける
// Param	: 読んだ glTF
//			: 形を持つノード
//			: 三角形の集まり
//			: ノードの番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::AddPrimitive(const Glb &glb, const GLBNODE &node, const GLBPRIMITIVE &prim, s32 nodeIndex)
{
	// 材質が決まっていなければ、白い材質を足す
	s32 material = prim.material;
	if ((material < 0) || (material >= (s32)glb.materials.size())) {
		if (materials.size() == glb.materials.size()) {
			materials.push_back({ "", -1, { 1.0, 1.0, 1.0, 1.0 } });
		}
		material = (s32)materials.size() - 1;
	}

	const GLBSKIN *skin = ((node.skin >= 0) && (node.skin < (s32)glb.skins.size())) ? &glb.skins[node.skin] : nullptr;
	std::vector<MTX> mtx;
	std::vector<MTX> normal;
	if (skin) {
		for (size_t i = 0; i < skin->joints.size(); i++) {
			mtx.push_back(mtxMultiply(glb.nodes[skin->joints[i]].world, skin->inverseBind[i]));
			normal.push_back(mtxNormal(mtx[i]));
		}
	}
	else {
		mtx.push_back(node.world);
		normal.push_back(mtxNormal(node.world));
	}
	std::vector<VERTEX> moved(prim.vertices.size());
	for (size_t i = 0; i < prim.vertices.size(); i++) {
		const GLBVERTEX &src = prim.vertices[i];
		VERTEX *v = &moved[i];
		v->uv[0] = src.uv[0];
		v->uv[1] = src.uv[1];
		if (!skin) {
			v->pos = mtxPoint(mtx[0], src.pos);
			v->nor = mtxVector(normal[0], src.nor);
			continue;
		}
		v->pos = { 0, 0, 0 };
		v->nor = { 0, 0, 0 };
		double total = 0.0;
		for (s32 j = 0; j < GLB_WEIGHTS; j++) {
			if ((src.weights[j] > 0.0) && (src.joints[j] < (s32)mtx.size())) {
				v->pos = vecAdd(v->pos, vecScale(mtxPoint(mtx[src.joints[j]], src.pos), src.weights[j]));
				v->nor = vecAdd(v->nor, vecScale(vecNormalize(mtxVector(normal[src.joints[j]], src.nor), { 0, 0, 0 }), src.weights[j]));
				total += src.weights[j];
			}
		}
		if (total > 0.0) {
			v->pos = vecScale(v->pos, 1.0 / total);
		}
	}

	for (size_t i = 0; i + 2 < prim.indices.size(); i += 3) {
		u32 index[3] = { prim.indices[i], prim.indices[i + 1], prim.indices[i + 2] };
		s32 bone = -1;
		s32 by = 0;					// 動かした行列の番号
		if (skin) {
			// 3つの頂点のウェイトを足して、一番大きいボーンに付ける
			std::map<s32, double> sum;
			s32 strong[3];
			for (s32 k = 0; k < 3; k++) {
				const GLBVERTEX &src = prim.vertices[index[k]];
				s32 best = 0;
				for (s32 j = 0; j < GLB_WEIGHTS; j++) {
					if ((src.weights[j] > 0.0) && (src.joints[j] < (s32)skin->joints.size())) {
						sum[src.joints[j]] += src.weights[j];
					}
					best = (src.weights[j] > src.weights[best]) ? j : best;
				}
				strong[k] = src.joints[best];
			}
			double most = 0.0;
			for (const auto &s : sum) {
				if (s.second > most) {
					most = s.second;
					by = s.first;
					bone = mBoneOf[skin->joints[by]];
				}
			}
			if ((strong[0] != strong[1]) || (strong[1] != strong[2])) {
				stat.shared++;
			}
		}
		else {
			bone = mBoneOf[nodeIndex];
		}
		if (bone < 0) {				// どのボーンにも引かれていない
			stat.dropped++;
			continue;
		}

		if (mtxDeterminant(mtx[by]) < 0.0) {		// 裏返しに置いてある形は、表裏が逆になるので、回る向きを直す
			std::swap(index[1], index[2]);
		}
		VERTEX v[3] = { moved[index[0]], moved[index[1]], moved[index[2]] };
		VEC3 face = vecNormalize(vecCross(vecSub(v[1].pos, v[0].pos), vecSub(v[2].pos, v[0].pos)), { 0, 1, 0 });
		for (s32 k = 0; k < 3; k++) {
			v[k].nor = vecNormalize(v[k].nor, face);		// 法線がなければ、面の向き
		}

		// 絵の繰り返しは使えないので、面ごとに、1枚目の絵の中へずらす。1枚の面の中で繰り返しているものは、直せない
		for (s32 k = 0; k < 2; k++) {
			double low = std::min(v[0].uv[k], std::min(v[1].uv[k], v[2].uv[k]));
			double shift = floor(low + UV_SLACK);
			for (VERTEX &p : v) {
				p.uv[k] -= shift;
			}
		}
		AddTriangle(bone, material, v);
	}
}
//--------------------------------------------------------------------------------------------------
// AddTriangle
// Desc		: 三角形を、ボーンと材質の組に足す
// Param	: ボーンの番号
//			: 材質の番号
//			: 頂点3つ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::AddTriangle(s32 bone, s32 material, const VERTEX *vertices)
{
	for (GROUP &g : mGroups) {
		if ((g.bone == bone) && (g.material == material)) {
			g.vertices.insert(g.vertices.end(), vertices, vertices + 3);
			return;
		}
	}
	mGroups.push_back({ bone, material, std::vector<VERTEX>(vertices, vertices + 3) });
}
//--------------------------------------------------------------------------------------------------
// CalcReach
// Desc		: ボーンごとに、自分と子孫に付いている頂点のうち、一番遠いものまでの長さを求める。動きを間引くときの、目安にする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::CalcReach()
{
	for (const GROUP &g : mGroups) {
		for (const VERTEX &v : g.vertices) {
			for (s32 bone = g.bone; bone >= 0; bone = bones[bone].parent) {
				const double *t = bones[bone].world.t;
				bones[bone].reach = std::max(bones[bone].reach, vecLength(vecSub(v.pos, { t[0], t[1], t[2] })));
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// BuildPart
// Desc		: 1つの組を、帯につないで、コマンドの列にする。大きすぎるときは、部品を分ける
// Param	: 読んだ glTF
//			: 組
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::BuildPart(const Glb &glb, const GROUP &group)
{
	const MTX inverse = mtxInverse(bones[group.bone].world);
	const s32 image = materials[group.material].image;
	const s32 words = (image >= 0) ? WORDS_T_N : WORDS_D_N;

	// チップに送る形に丸めてから、同じ頂点をまとめる。丸めた後で同じなら、見分けが付かない
	std::map<WORDS, u32> table;
	std::vector<WORDS> vertices;
	std::vector<u32> triangles;
	u32 index[3];
	for (size_t i = 0; i < group.vertices.size(); i++) {
		const VERTEX &v = group.vertices[i];
		VEC3 pos = mtxPoint(inverse, v.pos);
		VEC3 nor = mtxVector(inverse, v.nor);
		WORDS w = {};
		size_t n = 0;
		if (image >= 0) {
			// UV は、絵の中の画素の番号。小数はない
			const s32 size[2] = { glb.images[image].width, glb.images[image].height };
			for (s32 k = 0; k < 2; k++) {
				double texel = floor(v.uv[k] * size[k] + 0.5);
				double max = std::min(size[k] - 1, UV_MAX);
				if ((texel < 0.0) || (texel > size[k])) {
					stat.outUV++;
				}
				w[n++] = (s16)std::max(0.0, std::min(max, texel));
			}
		}
		for (double value : { pos.x / unit, pos.y / unit, pos.z / unit, nor.x, nor.y, nor.z }) {
			w[n++] = ToFixed(value);
		}
		auto it = table.find(w);
		if (it == table.end()) {
			it = table.insert(std::make_pair(w, (u32)vertices.size())).first;
			vertices.push_back(w);
		}
		index[i % 3] = it->second;
		if (i % 3 != 2) {
			continue;
		}

		// 場所が同じ頂点があると、面積がない
		auto isSame = [&](u32 a, u32 b) {
			return (std::equal(&vertices[a][n - 6], &vertices[a][n - 6] + 3, &vertices[b][n - 6]));
		};
		if (isSame(index[0], index[1]) || isSame(index[1], index[2]) || isSame(index[2], index[0])) {
			stat.dropped++;
			continue;
		}
		triangles.insert(triangles.end(), index, index + 3);
	}

	std::vector<STRIP> strips;
	stripBuild(&strips, triangles, COMMAND_WORDS / words);
	stat.triangles += (s32)(triangles.size() / 3);
	stat.strips += (s32)strips.size();

	MODELPART part = { group.bone, group.material, std::vector<u16>() };
	for (const STRIP &strip : strips) {
		size_t size = strip.size() * words;
		if (part.commands.size() + size + 1 > PART_WORDS) {
			parts.push_back(part);
			part.commands.clear();
		}
		part.commands.push_back((u16)(CMD_TRIANGLE_STRIP | ((image >= 0) ? VERTEX_T_N : VERTEX_D_N) | (size + 1)));
		for (u32 v : strip) {
			part.commands.insert(part.commands.end(), vertices[v].begin(), vertices[v].begin() + words);
		}
		stat.vertices += (s32)strip.size();
	}
	if (!part.commands.empty()) {
		parts.push_back(part);
	}
}
