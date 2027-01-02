//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: モデル変換ツール。glTF（.glb）を、HuC6273 で描ける形（.amdl）にする
//--------------------------------------------------------------------------------------------------
#include "argtable3/argtable3.h"
#include "common.h"
#include "glb.h"
#include "model.h"
#include "motion.h"
#include "output.h"
#include <memory>
#include <set>
#include <stdio.h>

#define	APP_NAME		("modelconv")
#define	APP_VERSION		("0.05")
#define	ERROR_MAX		(20)
#define	MOTION_MAX		(64)		// --motion を並べられる数
#define	KEEP_MAX		(64)
#define	TOLERANCE		(0.004)		// 動きを間引いてよいずれ。モデルの大きさに対する割合

static std::string GetBaseName(const char *filename);
static void PrintResult(const Glb &glb, const Model &model);
static std::string GetMotionName(const std::string &name, std::set<std::string> *used);
static bool ConvertMotions(const Model &model, Glb *glb, const std::string &base, const std::string &file, double tolerance, std::set<std::string> *used);

//--------------------------------------------------------------------------------------------------
// GetBaseName
// Desc		: 拡張子を取る
// Param	: ファイル名
// Return	: 拡張子のない名前
//--------------------------------------------------------------------------------------------------
static std::string GetBaseName(const char *filename)
{
	std::string name = filename;
	size_t dot = name.rfind('.');
	size_t slash = name.find_last_of("/\\");
	if ((dot != std::string::npos) && ((slash == std::string::npos) || (dot > slash))) {
		name.erase(dot);
	}
	return (name);
}
//--------------------------------------------------------------------------------------------------
// PrintResult
// Desc		: 変換した結果の数を出す
// Param	: 読んだ glTF
//			: モデル
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void PrintResult(const Glb &glb, const Model &model)
{
	const MODELSTAT &s = model.stat;
	size_t words = 0;
	for (const MODELPART &p : model.parts) {
		words += p.commands.size();
	}
	printf("  bones %d, materials %d, images %d, parts %d\n",
		(int)model.bones.size(), (int)model.materials.size(), (int)glb.images.size(), (int)model.parts.size());
	printf("  triangles %d, strips %d, vertices %d (list: %d, %.2f per triangle)\n",
		s.triangles, s.strips, s.vertices, s.triangles * 3, (double)s.vertices / s.triangles);
	for (const MODELPART &p : model.jointParts) {
		words += p.commands.size();
	}
	printf("  commands %d bytes, 1.0 = %.4f m\n", (int)(words * 2), model.unit);
	for (size_t i = 0; i < model.materials.size(); i++) {
		const MODELMATERIAL &m = model.materials[i];
		printf("  material %d: %s", (int)i, m.name.empty() ? "(no name)" : m.name.c_str());
		if (m.image >= 0) {
			printf(", image %d (%dx%d)", m.image, glb.images[m.image].width, glb.images[m.image].height);
		}
		printf("\n");
	}
	if ((int)model.bones.size() < model.sourceBones) {
		printf("  bones were reduced from %d. Error in the worst frame: %.1f mm on average\n", model.sourceBones, model.reduceError * 1000.0);
	}
	if (s.joints > 0) {
		printf("  joints: %d triangles are shared by two or more bones. The CPU moves their %d vertices\n", s.joints, (int)model.jointVertices.size());
	}
	if (s.dropped > 0) {
		printf("  %d triangles have no area and were removed.\n", s.dropped);
	}
	if (s.outUV > 0) {
		printf("  warning: %d UVs are out of the picture and were clamped. Repeated textures are not supported.\n", s.outUV);
	}
	for (const GLBIMAGE &image : glb.images) {
		if ((image.width > 256) || (image.height > 256)) {
			printf("  warning: image %d is %dx%d. HuC6273 can use up to 256x256.\n", (int)(&image - glb.images.data()), image.width, image.height);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// GetMotionName
// Desc		: 動きのファイルに付ける名前。英数字だけの名前なら、そのまま使う。ほかの動きと同じになるなら、後ろに番号を付ける
// Param	: 動きの名前
//			: もう使った名前。決めた名前を足す
// Return	: 名前
//--------------------------------------------------------------------------------------------------
static std::string GetMotionName(const std::string &name, std::set<std::string> *used)
{
	bool isOk = !name.empty();
	for (char c : name) {
		isOk = isOk && (((c >= '0') && (c <= '9')) || ((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z')) || (c == '_') || (c == '-'));
	}
	const std::string head = isOk ? name : std::string("motion");
	std::string result = head;
	for (s32 i = 2; !used->insert(result).second; i++) {
		result = head + std::to_string(i);
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// ConvertMotions
// Desc		: glTF に入っている動きを、全部変換する
// Param	: モデル
//			: 動きが入っている glTF
//			: 出力する名前（拡張子なし）
//			: 動きだけのファイルなら、その名前（拡張子なし）。中の動きが1つなら、これを動きの名前にする。モデルの中の動きなら空
//			: ずれの上限（m）
//			: もう使った名前
// Return	: できれば true
//--------------------------------------------------------------------------------------------------
static bool ConvertMotions(const Model &model, Glb *glb, const std::string &base, const std::string &file, double tolerance, std::set<std::string> *used)
{
	for (const GLBANIMATION &a : glb->animations) {
		Motion motion;
		const bool isFile = !file.empty() && (glb->animations.size() == 1);
		const std::string name = GetMotionName(isFile ? file.substr(file.find_last_of("/\\") + 1) : a.name, used);
		if (!motion.build(model, glb, a, tolerance) || !outputMotion(motion, base + "_" + name + ".amot")) {
			return (false);
		}
		size_t keys = 0;
		for (const MOTIONTRACK &t : motion.tracks) {
			keys += t.rotates.size() + t.moves.size();
		}
		printf("  motion %s: %.2f s, bones %d, keys %d (every frame: %d)\n",
			name.c_str(), (double)motion.length / MOTION_RATE, (int)motion.tracks.size(), (int)keys, motion.sampleCount);
		if (motion.missing > 0) {
			printf("  warning: %d bones are not in the motion. They keep the rest pose.\n", motion.missing);
		}
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ
// Param	: 引数の数
//			: 引数
// Return	: 0=成功
//			: -1=失敗
//--------------------------------------------------------------------------------------------------
int main(int argc, char *argv[])
{
	struct arg_lit *help = arg_lit0("h", "help", "show this help");
	struct arg_str *output = arg_str0("o", NULL, "<file>", "output filename (without extension)");
	struct arg_dbl *error = arg_dbl0(NULL, "error", "<m>", "allowed error of motion in meters (default: 0.4% of the model size)");
	struct arg_int *boneMax = arg_int0(NULL, "bones", "<n>", "reduce bones to this number. Motions decide which bones are merged into their parents");
	struct arg_str *keep = arg_strn(NULL, "keep", "<name>", 0, KEEP_MAX, "bone to keep when reducing (for holding things, etc.)");
	struct arg_file *motion = arg_filen(NULL, "motion", "<file.glb>", 0, MOTION_MAX, "read motions from another file. Bones are matched by name");
	struct arg_file *input = arg_file1(NULL, NULL, "<file.glb>", "input model (glTF 2.0 binary)");
	struct arg_end *end = arg_end(ERROR_MAX);
	void *table[] = { output, error, boneMax, keep, motion, help, input, end };
	int result = -1;

	int errors = arg_parse(argc, argv, table);
	if ((help->count > 0) || (argc < 2)) {
		printf("%s %s\n\nUsage: %s", APP_NAME, APP_VERSION, APP_NAME);
		arg_print_syntax(stdout, table, "\n");
		arg_print_glossary(stdout, table, "  %-25s %s\n");
		result = 0;
	}
	else if (errors > 0) {
		arg_print_errors(stderr, end, APP_NAME);
		fprintf(stderr, "Try '%s --help' for more information.\n", APP_NAME);
	}
	else {
		std::string base = (output->count > 0) ? std::string(output->sval[0]) : GetBaseName(input->filename[0]);
		Glb glb;
		Model model;
		bool isOk = glb.load(input->filename[0]);

		// 動きは、ボーンを減らすときにも見るので、先に全部読む
		std::vector<std::unique_ptr<Glb> > others;
		GLBLIST motions(1, &glb);
		for (s32 i = 0; isOk && (i < motion->count); i++) {
			others.push_back(std::unique_ptr<Glb>(new Glb));
			isOk = others.back()->load(motion->filename[i]);
			motions.push_back(others.back().get());
		}
		const std::vector<std::string> keeps(keep->sval, keep->sval + keep->count);
		if (isOk && model.build(&glb, (boneMax->count > 0) ? boneMax->ival[0] : 0, keeps, motions) && outputModel(model, base) && outputImages(glb, base)) {
			PrintResult(glb, model);

			double size = 0.0;
			for (const MODELBONE &b : model.bones) {
				size = (b.reach > size) ? b.reach : size;
			}
			double tolerance = (error->count > 0) ? error->dval[0] : (size * TOLERANCE);
			std::set<std::string> used;
			for (size_t i = 0; isOk && (i < motions.size()); i++) {
				isOk = ConvertMotions(model, motions[i], base, (i > 0) ? GetBaseName(motion->filename[i - 1]) : std::string(), tolerance, &used);
			}
			result = isOk ? 0 : -1;
		}
	}
	arg_freetable(table, sizeof(table) / sizeof(table[0]));
	return (result);
}
