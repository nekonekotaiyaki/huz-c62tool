//--------------------------------------------------------------------------------------------------
// File		: model.cpp
// Desc		: モデルを、HuC6273 で描ける形に組み直す
//			: HuC6273 は、帯の途中で行列を替えられない。だから、頂点を、一番強く引かれているボーンに1つずつ付けて（ウェイトは 1.0 になる）、3つの頂点のボーンが同じ三角形を、ボーンごとの部品に切り分ける
//			: ボーンが違う三角形は、別に分けておく。頂点のボーンのうち1つの座標で持って、ほかのボーンの頂点だけを、再生する側が CPU で動かす
//			: 同じ頂点は、いつも同じボーンで動くので、部品との間に隙間はできない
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
#define	WELD_RATE			(100000.0)		// 0.01mm より近い頂点は、同じ場所にあると考える
#define	JOINT_ROOM			(1.25)			// 動きで骨の長さが少し変わっても、座標があふれないための余裕
#define	DIVIDE_LOOP			(8)				// またがる三角形の分け方を、見直す回数
#define	SAMPLE_POINTS		(32)			// ボーンを減らすときに、ボーン1つで調べる点の数
#define	SAMPLE_TIME			(1.0 / 15.0)	// 動きを調べる間隔（秒）
#define	BEND_SIN			(0.2588)		// 動きがないときに、曲げてみる角度（30度）の、半分の sin
#define	UV_SLACK			(0.001)			// UV の計算のずれ。これくらいなら、0 と見なす

typedef std::array<s16, WORDS_T_N>	WORDS;		// チップに送る形の頂点。足りないところは 0

static s16 ToFixed(double v);
static s32 PutUV(s16 *out, const GLBIMAGE &image, const double *uv);
static void PutPoint(s16 *out, const MTX &bone, const VEC3 &pos, const VEC3 &nor, double unit);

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
//			: ボーンの数の上限。0 なら減らさない
//			: 残すボーンの名前
//			: 減らすボーンを選ぶのに使う動き
// Return	: 描くものがあれば true
//--------------------------------------------------------------------------------------------------
bool Model::build(Glb *source, s32 boneMax, const std::vector<std::string> &keeps, const GLBLIST &motions)
{
	const Glb &glb = *source;
	stat = {};
	reduceError = 0.0;
	BuildBones(glb);
	BuildGroups(glb);
	sourceBones = (s32)bones.size();
	if ((boneMax > 0) && (sourceBones > boneMax)) {
		ReduceBones(boneMax, keeps, motions);
		source->pose(GLBANIMATION(), 0.0);		// 動きを調べるのに使ったので、休みの姿勢に戻す

		// ボーンが変わったので、三角形を振り分け直す
		stat = {};
		materials.clear();
		mGroups.clear();
		mBoneAt.clear();
		BuildGroups(glb);
	}
	if (mGroups.empty()) {
		fprintf(stderr, "no triangle is found.\n");
		return (false);
	}

	CalcReach();

	DivideJoints();
	CalcUnit();
	mJointWords = 0;
	mPlaces.clear();
	for (const GROUP &g : mGroups) {
		BuildPart(glb, g);
	}
	for (const auto &it : mPlaces) {		// 部品のボーン、付いているボーンの順に並んでいる
		JOINTVERTEX v;
		v.base = it.first[0];
		v.bone = it.first[1];
		std::copy(it.first.begin() + 2, it.first.end(), v.words);
		v.places = it.second;
		jointVertices.push_back(v);
	}
	return (true);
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
// ReduceBones
// Desc		: ボーンを、親にまとめて減らす
//			: まとめたボーンの頂点は、親に付いて動くので、その分だけずれる。全部の動きの中で、ずれ（頂点の動く長さ × 受け持つ面積）が一番増えないものから、1つずつまとめる。子のボーンは、まとめた先の子になるので、ずれない
// Param	: ボーンの数の上限
//			: 残すボーンの名前
//			: 動き。なければ、どのボーンも同じだけ曲がると考える
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::ReduceBones(s32 boneMax, const std::vector<std::string> &keeps, const GLBLIST &motions)
{
	struct POINT {
		VEC3	pos;
		double	area;
	};
	const s32 count = (s32)bones.size();

	// ボーンごとに、三角形の真ん中を代わりの点にする
	std::vector<std::vector<POINT> > points(count);
	double total = 0.0;
	for (const GROUP &g : mGroups) {
		const size_t triangles = g.vertices.size() / 3;
		const size_t step = triangles / SAMPLE_POINTS + 1;
		for (size_t i = 0; i < triangles; i += step) {
			const VERTEX *v = &g.vertices[i * 3];
			POINT p;
			p.pos = vecScale(vecAdd(vecAdd(v[0].pos, v[1].pos), v[2].pos), 1.0 / 3.0);
			p.area = vecLength(vecCross(vecSub(v[1].pos, v[0].pos), vecSub(v[2].pos, v[0].pos))) * 0.5 * step;
			total += p.area;
			if (g.bone >= 0) {
				points[g.bone].push_back(p);
				continue;
			}
			for (s32 k = 0; k < 3; k++) {			// またがっているので、頂点ごとに分ける
				points[v[k].bone].push_back({ v[k].pos, p.area / 3.0 });
			}
		}
	}

	// 1コマごとに、休みの姿勢から、どう動いたか
	std::vector<std::vector<MTX> > frames;
	std::vector<MTX> back;
	for (const MODELBONE &b : bones) {
		back.push_back(mtxInverse(b.world));
	}
	for (Glb *motion : motions) {
		std::map<std::string, s32> table;
		for (size_t i = 0; i < motion->nodes.size(); i++) {
			table.insert(std::make_pair(motion->nodes[i].name, (s32)i));
		}
		for (const GLBANIMATION &a : motion->animations) {
			for (double time = 0.0; time <= a.length; time += SAMPLE_TIME) {
				motion->pose(a, time);
				std::vector<MTX> now;
				std::vector<MTX> moved;
				for (s32 i = 0; i < count; i++) {
					auto it = table.find(bones[i].name);
					const MTX parent = (bones[i].parent >= 0) ? now[bones[i].parent] : mtxIdentity();
					now.push_back((it != table.end()) ? mtxOrthonormal(motion->nodes[it->second].world) : mtxMultiply(parent, bones[i].local));
					moved.push_back(mtxMultiply(now[i], back[i]));
				}
				frames.push_back(moved);
			}
		}
	}
	if (frames.empty()) {			// 動きがなければ、1つずつのボーンを、3つの軸に曲げてみる
		for (s32 axis = 0; axis < 3; axis++) {
			QUAT bend = { (axis == 0) ? BEND_SIN : 0.0, (axis == 1) ? BEND_SIN : 0.0, (axis == 2) ? BEND_SIN : 0.0, sqrt(1.0 - BEND_SIN * BEND_SIN) };
			std::vector<MTX> now;
			std::vector<MTX> moved;
			for (s32 i = 0; i < count; i++) {
				MTX local = mtxMultiply(bones[i].local, mtxFromTRS({ 0, 0, 0 }, bend, { 1, 1, 1 }));
				now.push_back((bones[i].parent >= 0) ? mtxMultiply(now[bones[i].parent], local) : bones[i].world);
				moved.push_back(mtxMultiply(now[i], back[i]));
			}
			frames.push_back(moved);
		}
	}

	// 元のボーン from の頂点が、to に付いて動いたときのずれ。一番悪いコマ
	auto error = [&](s32 from, s32 to) {
		double worst = 0.0;
		for (const std::vector<MTX> &f : frames) {
			double sum = 0.0;
			for (const POINT &p : points[from]) {
				sum += vecLength(vecSub(mtxPoint(f[from], p.pos), mtxPoint(f[to], p.pos))) * p.area;
			}
			worst = std::max(worst, sum);
		}
		return (worst);
	};

	std::vector<s32> owner(count);			// 元のボーンの頂点を、今どのボーンが動かしているか
	std::vector<double> now(count, 0.0);	// そのずれ
	std::vector<u8> isAlive(count, 1);
	for (s32 i = 0; i < count; i++) {
		owner[i] = i;
	}
	for (s32 rest = count; rest > boneMax; rest--) {
		s32 best = -1;
		double bestCost = 0.0;
		for (s32 i = 0; i < count; i++) {
			if (!isAlive[i] || (bones[i].parent < 0) || (std::find(keeps.begin(), keeps.end(), bones[i].name) != keeps.end())) {
				continue;
			}
			double cost = 0.0;
			for (s32 j = 0; j < count; j++) {
				if (owner[j] == i) {
					cost += error(j, bones[i].parent) - now[j];
				}
			}
			if ((best < 0) || (cost < bestCost)) {
				best = i;
				bestCost = cost;
			}
		}
		if (best < 0) {
			break;							// これ以上は減らせない
		}
		const s32 parent = bones[best].parent;
		isAlive[best] = 0;
		for (s32 i = 0; i < count; i++) {
			if (owner[i] == best) {
				owner[i] = parent;
				now[i] = error(i, parent);
			}
			if (isAlive[i] && (bones[i].parent == best)) {
				bones[i].parent = parent;
				bones[i].local = mtxMultiply(back[parent], bones[i].world);
			}
		}
	}
	for (double e : now) {
		reduceError += (total > 0.0) ? (e / total) : 0.0;
	}

	// 番号を詰める。順番は変えないので、親は前にあるまま
	std::vector<MODELBONE> alive;
	std::vector<s32> newNo(count, -1);
	for (s32 i = 0; i < count; i++) {
		if (isAlive[i]) {
			newNo[i] = (s32)alive.size();
			alive.push_back(bones[i]);
			if (bones[i].parent >= 0) {
				alive.back().parent = newNo[bones[i].parent];
			}
		}
	}
	bones = alive;
	for (size_t i = 0; i < mBoneOf.size(); i++) {
		if (mBoneOf[i] >= 0) {
			mBoneOf[i] = newNo[owner[mBoneOf[i]]];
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
			v->bone = mBoneOf[nodeIndex];
			continue;
		}
		v->pos = { 0, 0, 0 };
		v->nor = { 0, 0, 0 };
		double total = 0.0;
		std::map<s32, double> sum;		// まとめたボーンごとの、引く強さ
		for (s32 j = 0; j < GLB_WEIGHTS; j++) {
			if ((src.weights[j] > 0.0) && (src.joints[j] < (s32)mtx.size())) {
				sum[mBoneOf[skin->joints[src.joints[j]]]] += src.weights[j];
				v->pos = vecAdd(v->pos, vecScale(mtxPoint(mtx[src.joints[j]], src.pos), src.weights[j]));
				v->nor = vecAdd(v->nor, vecScale(vecNormalize(mtxVector(normal[src.joints[j]], src.nor), { 0, 0, 0 }), src.weights[j]));
				total += src.weights[j];
			}
		}
		if (total > 0.0) {
			v->pos = vecScale(v->pos, 1.0 / total);
		}
		v->bone = -1;					// 一番強く引いているボーンに付ける
		double most = 0.0;
		for (const auto &p : sum) {
			if (p.second > most) {
				most = p.second;
				v->bone = p.first;
			}
		}
		if (v->bone >= 0) {
			v->bone = FindBone(v->pos, v->bone);
		}
	}

	for (size_t i = 0; i + 2 < prim.indices.size(); i += 3) {
		u32 index[3] = { prim.indices[i], prim.indices[i + 1], prim.indices[i + 2] };
		if ((moved[index[0]].bone < 0) || (moved[index[1]].bone < 0) || (moved[index[2]].bone < 0)) {		// どのボーンにも引かれていない
			stat.dropped++;
			continue;
		}
		s32 by = 0;					// 動かした行列の番号
		for (size_t j = 0; skin && (j < skin->joints.size()); j++) {
			by = (mBoneOf[skin->joints[j]] == moved[index[0]].bone) ? (s32)j : by;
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
		AddTriangle(material, v);
	}
}
//--------------------------------------------------------------------------------------------------
// FindBone
// Desc		: 同じ場所の頂点は、絵の継ぎ目などで分かれていても、同じボーンに付ける。違うと、動いたときに離れてしまう
// Param	: 場所
//			: 付けたいボーン
// Return	: 付けるボーン。その場所の頂点が前にあれば、そのボーン
//--------------------------------------------------------------------------------------------------
s32 Model::FindBone(const VEC3 &pos, s32 bone)
{
	const std::array<s64, 3> key = { { (s64)floor(pos.x * WELD_RATE + 0.5), (s64)floor(pos.y * WELD_RATE + 0.5), (s64)floor(pos.z * WELD_RATE + 0.5) } };
	return (mBoneAt.insert(std::make_pair(key, bone)).first->second);
}
//--------------------------------------------------------------------------------------------------
// AddTriangle
// Desc		: 三角形を、ボーンと材質の組に足す。頂点のボーンがそろっていなければ、またがる三角形の組に足す
// Param	: 材質の番号
//			: 頂点3つ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::AddTriangle(s32 material, const VERTEX *vertices)
{
	const bool isOne = (vertices[0].bone == vertices[1].bone) && (vertices[1].bone == vertices[2].bone);
	const s32 bone = isOne ? vertices[0].bone : -1;		// またがるものは、後で DivideJoints が分ける
	for (GROUP &g : mGroups) {
		if ((g.bone == bone) && (g.material == material)) {
			g.vertices.insert(g.vertices.end(), vertices, vertices + 3);
			return;
		}
	}
	mGroups.push_back({ bone, material, !isOne, std::vector<VERTEX>(vertices, vertices + 3) });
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
			for (s32 bone = v.bone; bone >= 0; bone = bones[bone].parent) {
				const double *t = bones[bone].world.t;
				bones[bone].reach = std::max(bones[bone].reach, vecLength(vecSub(v.pos, { t[0], t[1], t[2] })));
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// PutUV
// Desc		: UV を、絵の中の画素の番号にする。小数はない。絵の外なら、端に寄せる
// Param	: 出力先（2つ）
//			: 絵
//			: UV
// Return	: 絵の外だった数
//--------------------------------------------------------------------------------------------------
static s32 PutUV(s16 *out, const GLBIMAGE &image, const double *uv)
{
	const s32 size[2] = { image.width, image.height };
	s32 count = 0;
	for (s32 i = 0; i < 2; i++) {
		double texel = floor(uv[i] * size[i] + 0.5);
		double max = std::min(size[i] - 1, UV_MAX);
		count += ((texel < 0.0) || (texel > size[i])) ? 1 : 0;
		out[i] = (s16)std::max(0.0, std::min(max, texel));
	}
	return (count);
}
//--------------------------------------------------------------------------------------------------
// PutPoint
// Desc		: 場所と法線を、ボーンから見た、チップの形にする
// Param	: 出力先（6つ）
//			: ボーンの姿勢
//			: 場所
//			: 法線
//			: 座標の 1.0 の長さ
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void PutPoint(s16 *out, const MTX &bone, const VEC3 &pos, const VEC3 &nor, double unit)
{
	const MTX inverse = mtxInverse(bone);
	const VEC3 p = mtxPoint(inverse, pos);
	const VEC3 n = mtxVector(inverse, nor);
	s32 i = 0;
	for (double value : { p.x / unit, p.y / unit, p.z / unit, n.x, n.y, n.z }) {
		out[i++] = ToFixed(value);
	}
}
//--------------------------------------------------------------------------------------------------
// DivideJoints
// Desc		: またがる三角形を、どのボーンの座標で持つか決めて、組に分ける。CPU が動かす頂点と、計算する行列が、なるべく少なくなるように選ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::DivideJoints()
{
	std::vector<GROUP> sources;
	for (size_t i = 0; i < mGroups.size(); ) {
		if (mGroups[i].isJoint) {
			sources.push_back(mGroups[i]);
			mGroups.erase(mGroups.begin() + i);
		}
		else {
			i++;
		}
	}

	// 三角形ごとに、頂点の番号とボーン。同じ場所で法線も同じなら、1つと数える
	struct FACE {
		const GROUP	*group;
		size_t		top;
		s32			vertex[3];
		s32			bone[3];
		s32			base;
	};
	std::vector<FACE> faces;
	std::map<std::array<s64, 7>, s32> table;
	for (const GROUP &g : sources) {
		for (size_t i = 0; i < g.vertices.size(); i += 3) {
			FACE f = { &g, i, {}, {}, g.vertices[i].bone };
			for (s32 k = 0; k < 3; k++) {
				const VERTEX &v = g.vertices[i + k];
				std::array<s64, 7> key = { { v.bone } };
				s32 n = 1;
				for (double value : { v.pos.x, v.pos.y, v.pos.z, v.nor.x, v.nor.y, v.nor.z }) {
					key[n] = (s64)floor(value * ((n <= 3) ? WELD_RATE : FIXED_ONE) + 0.5);
					n++;
				}
				f.vertex[k] = table.insert(std::make_pair(key, (s32)table.size())).first->second;
				f.bone[k] = v.bone;
			}
			faces.push_back(f);
		}
	}

	// 動かす頂点と、行列を、何枚の三角形が使っているか。1枚ずつ、増えるのが一番少ないボーンに付け替えていく
	std::map<std::pair<s32, s32>, s32> useVertex;
	std::map<std::pair<s32, s32>, s32> useBone;
	auto count = [&](const FACE &f, s32 base, s32 add) {
		s32 cost = 0;
		for (s32 k = 0; k < 3; k++) {
			if (f.bone[k] != base) {
				s32 *v = &useVertex[std::make_pair(base, f.vertex[k])];
				s32 *b = &useBone[std::make_pair(base, f.bone[k])];
				cost += ((*v == 0) ? 1 : 0) + ((*b == 0) ? 1 : 0);
				*v += add;
				*b += add;
			}
		}
		return (cost);
	};
	for (const FACE &f : faces) {
		count(f, f.base, 1);
	}
	for (s32 loop = 0; loop < DIVIDE_LOOP; loop++) {
		for (FACE &f : faces) {
			count(f, f.base, -1);
			s32 best = f.base;
			for (s32 k = 0; k < 3; k++) {
				if (count(f, f.bone[k], 0) < count(f, best, 0)) {
					best = f.bone[k];
				}
			}
			f.base = best;
			count(f, f.base, 1);
		}
	}

	std::map<std::pair<s32, s32>, GROUP> groups;
	for (const FACE &f : faces) {
		GROUP *g = &groups[std::make_pair(f.base, f.group->material)];
		g->bone = f.base;
		g->material = f.group->material;
		g->isJoint = true;
		g->vertices.insert(g->vertices.end(), f.group->vertices.begin() + f.top, f.group->vertices.begin() + f.top + 3);
	}
	for (const auto &it : groups) {
		mGroups.push_back(it.second);
	}
}
//--------------------------------------------------------------------------------------------------
// GetPathLength
// Desc		: 2つのボーンの間を、骨をたどって測る。どう曲げても、これより離れることはない
// Param	: ボーンの番号
//			: ボーンの番号
// Return	: 長さ
//--------------------------------------------------------------------------------------------------
double Model::GetPathLength(s32 a, s32 b) const
{
	double length = 0.0;
	while (a != b) {
		s32 *child = (a > b) ? &a : &b;			// 親は、自分より前にある
		const double *t = bones[*child].local.t;
		length += vecLength({ t[0], t[1], t[2] });
		*child = bones[*child].parent;			// 根元が別なら、両方とも -1 になるまで
	}
	return (length);
}
//--------------------------------------------------------------------------------------------------
// CalcUnit
// Desc		: 座標の 1.0 の長さを決める。ボーンから一番遠い頂点が、ちょうど収まるようにする。CPU が動かす頂点は、どう曲げても収まるようにする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::CalcUnit()
{
	unit = 0.0;
	for (const GROUP &g : mGroups) {
		for (const VERTEX &v : g.vertices) {
			VEC3 p = mtxPoint(mtxInverse(bones[v.bone].world), v.pos);
			if (v.bone == g.bone) {
				unit = std::max(unit, std::max(fabs(p.x), std::max(fabs(p.y), fabs(p.z))));
			}
			else {
				unit = std::max(unit, (GetPathLength(g.bone, v.bone) + vecLength(p)) * JOINT_ROOM);
			}
		}
	}
	if (unit <= 0.0) {
		unit = 1.0;
	}
}
//--------------------------------------------------------------------------------------------------
// BuildPart
// Desc		: 1つの組を、帯につないで、コマンドの列にする。大きすぎるときは、いくつかに分ける
// Param	: 読んだ glTF
//			: 組
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Model::BuildPart(const Glb &glb, const GROUP &group)
{
	const s32 image = materials[group.material].image;
	const s32 words = (image >= 0) ? WORDS_T_N : WORDS_D_N;
	const size_t top = (image >= 0) ? 2 : 0;			// 場所が始まるところ

	// チップに送る形に丸めてから、同じ頂点をまとめる。丸めた後で同じなら、見分けが付かない
	typedef std::pair<WORDS, s32> POINT;				// 付いているボーンも比べる
	std::map<POINT, u32> table;
	std::vector<const POINT *> points;
	std::vector<const VERTEX *> vertices;
	std::vector<u32> triangles;
	u32 index[3];
	for (size_t i = 0; i < group.vertices.size(); i++) {
		const VERTEX &v = group.vertices[i];
		WORDS w = {};
		if (image >= 0) {
			stat.outUV += PutUV(&w[0], glb.images[image], v.uv);
		}
		PutPoint(&w[top], bones[group.bone].world, v.pos, v.nor, unit);
		auto it = table.insert(std::make_pair(POINT(w, v.bone), (u32)points.size()));
		if (it.second) {
			points.push_back(&it.first->first);
			vertices.push_back(&v);
		}
		index[i % 3] = it.first->second;
		if (i % 3 != 2) {
			continue;
		}

		// 場所が同じ頂点があると、面積がない
		auto isSame = [&](u32 a, u32 b) {
			const POINT &p = *points[a];
			const POINT &q = *points[b];
			return ((p.second == q.second) && std::equal(&p.first[top], &p.first[top] + 3, &q.first[top]));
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
	stat.joints += group.isJoint ? (s32)(triangles.size() / 3) : 0;
	stat.strips += (s32)strips.size();
	std::vector<MODELPART> *out = group.isJoint ? &jointParts : &parts;
	std::vector<u16> *commands = nullptr;
	for (const STRIP &strip : strips) {
		size_t size = strip.size() * words;
		if (!commands || (commands->size() + size + 1 > PART_WORDS)) {
			out->push_back({ group.bone, group.material, std::vector<u16>() });
			commands = &out->back().commands;
		}
		commands->push_back((u16)(CMD_TRIANGLE_STRIP | ((image >= 0) ? VERTEX_T_N : VERTEX_D_N) | (size + 1)));
		mJointWords += group.isJoint ? 1 : 0;
		for (u32 no : strip) {
			const WORDS &w = points[no]->first;
			commands->insert(commands->end(), w.begin(), w.begin() + words);
			if (!group.isJoint) {
				continue;
			}
			const VERTEX &v = *vertices[no];
			if (v.bone != group.bone) {
				std::array<s16, 8> key;
				key[0] = (s16)group.bone;
				key[1] = (s16)v.bone;
				PutPoint(&key[2], bones[v.bone].world, v.pos, v.nor, unit);
				mPlaces[key].push_back(mJointWords + (s32)top);
			}
			mJointWords += words;
		}
		stat.vertices += (s32)strip.size();
	}
}
