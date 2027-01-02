//--------------------------------------------------------------------------------------------------
// File		: glb.h
// Desc		: glTF（.glb）を読んで、そのままの形で持つ
//			: 仕様: Khronos glTF 2.0
//--------------------------------------------------------------------------------------------------
#ifndef	__MODELCONV_GLB_H__
#define	__MODELCONV_GLB_H__

#include "common.h"
#include "json.h"
#include "vecmath.h"
#include <string>
#include <vector>

#define	GLB_WEIGHTS		(4)

// 頂点。ボーンの番号は、スキンの中の番号
struct GLBVERTEX {
	VEC3	pos;
	VEC3	nor;
	double	uv[2];
	s32		joints[GLB_WEIGHTS];
	double	weights[GLB_WEIGHTS];
};

// 材質が1つの、三角形の集まり
struct GLBPRIMITIVE {
	s32						material;		// なければ -1
	bool					hasUV;
	std::vector<GLBVERTEX>	vertices;
	std::vector<u32>		indices;		// 3つで三角形1枚
};
struct GLBMESH {
	std::vector<GLBPRIMITIVE>	primitives;
};
struct GLBNODE {
	std::string	name;
	s32			parent;			// なければ -1
	s32			mesh;
	s32			skin;
	VEC3		translation;	// local を、3つに分けたもの。行列で入っていたノードは、動かせないので使わない
	QUAT		rotation;
	VEC3		scale;
	MTX			local;
	MTX			world;
};
struct GLBSKIN {
	std::vector<s32>	joints;		// ノードの番号
	std::vector<MTX>	inverseBind;
};
struct GLBMATERIAL {
	std::string	name;
	s32			image;				// なければ -1
	double		color[4];
};
struct GLBIMAGE {
	std::string		name;
	std::string		ext;			// .png か .jpg
	std::vector<u8>	data;
	s32				width;
	s32				height;
};

// ノード1つの、位置か回転か拡大の動き
enum GLBPATH { GLBPATH_TRANSLATION, GLBPATH_ROTATION, GLBPATH_SCALE };
enum GLBCURVE { GLBCURVE_STEP, GLBCURVE_LINEAR, GLBCURVE_CUBIC };
struct GLBCHANNEL {
	s32					node;
	GLBPATH				path;
	GLBCURVE			curve;
	std::vector<double>	times;		// 秒
	std::vector<double>	values;		// 3つか4つずつ。GLBCURVE_CUBIC は、キー1つに、入る傾き、値、出る傾きの3組
};
struct GLBANIMATION {
	std::string				name;
	double					length;		// 秒
	std::vector<GLBCHANNEL>	channels;
};

class Glb {
public:
	bool load(const char *filename);

	// 動きの、ある時刻の姿勢を求めて、ノードの world に入れる。動いていないノードは、休みの姿勢になる
	bool pose(const GLBANIMATION &animation, double time);

	std::vector<GLBNODE>		nodes;
	std::vector<GLBMESH>		meshes;
	std::vector<GLBSKIN>		skins;
	std::vector<GLBMATERIAL>	materials;
	std::vector<GLBIMAGE>		images;
	std::vector<GLBANIMATION>	animations;

private:
	bool LoadNodes();
	bool LoadMeshes();
	bool LoadPrimitive(GLBPRIMITIVE *out, const Json &prim);
	bool LoadSkins();
	bool LoadMaterials();
	bool LoadImages();
	bool LoadAnimations();
	bool CalcWorldAll();
	bool ReadAccessor(std::vector<double> *out, s32 index, s32 components);
	bool CalcWorld(s32 index, std::vector<u8> *state);

	Json			mJson;
	std::vector<u8>	mBin;
	std::vector<u8>	mIsMatrix;		// ノードが、行列で入っていたか
};

#endif	// __MODELCONV_GLB_H__
