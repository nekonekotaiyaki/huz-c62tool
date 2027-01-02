//--------------------------------------------------------------------------------------------------
// File		: json.cpp
// Desc		: JSON を読む
//--------------------------------------------------------------------------------------------------
#include "json.h"
#include <stdlib.h>
#include <string.h>

// 入れ子の上限。壊れたファイルで、スタックを使い切らないため
#define	DEPTH_MAX		(64)

static const Json sNull;
static const std::string sEmpty;

class Json::Parser {
public:
	Parser(const char *p, const char *end) : mP(p), mEnd(end) { }
	bool value(Json *out, s32 depth);
	void skipSpace();
	bool isEnd() const { return (mP >= mEnd); }

private:
	bool string(std::string *out);
	bool word(const char *text);
	bool hex4(u32 *out);
	void putUtf8(std::string *out, u32 code);
	char peek() const { return ((mP < mEnd) ? *mP : '\0'); }

	const char	*mP;
	const char	*mEnd;
};

//--------------------------------------------------------------------------------------------------
// skipSpace
// Desc		: 空白をとばす
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Json::Parser::skipSpace()
{
	while ((mP < mEnd) && ((*mP == ' ') || (*mP == '\t') || (*mP == '\n') || (*mP == '\r'))) {
		mP++;
	}
}
//--------------------------------------------------------------------------------------------------
// word
// Desc		: 決まった言葉なら、読み進める
// Param	: 言葉
// Return	: 合っていれば true
//--------------------------------------------------------------------------------------------------
bool Json::Parser::word(const char *text)
{
	size_t n = strlen(text);
	if (((size_t)(mEnd - mP) < n) || (memcmp(mP, text, n) != 0)) {
		return (false);
	}
	mP += n;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// hex4
// Desc		: 16進4桁を読む
// Param	: 出力先
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Json::Parser::hex4(u32 *out)
{
	*out = 0;
	for (s32 i = 0; i < 4; i++) {
		char c = peek();
		u32 v;
		if ((c >= '0') && (c <= '9')) {
			v = c - '0';
		}
		else if ((c >= 'a') && (c <= 'f')) {
			v = c - 'a' + 10;
		}
		else if ((c >= 'A') && (c <= 'F')) {
			v = c - 'A' + 10;
		}
		else {
			return (false);
		}
		*out = (*out << 4) | v;
		mP++;
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// putUtf8
// Desc		: 1文字を UTF-8 で足す
// Param	: 足す先
//			: 文字の番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Json::Parser::putUtf8(std::string *out, u32 code)
{
	if (code < 0x80) {
		*out += (char)code;
	}
	else if (code < 0x800) {
		*out += (char)(0xc0 | (code >> 6));
		*out += (char)(0x80 | (code & 0x3f));
	}
	else if (code < 0x10000) {
		*out += (char)(0xe0 | (code >> 12));
		*out += (char)(0x80 | ((code >> 6) & 0x3f));
		*out += (char)(0x80 | (code & 0x3f));
	}
	else {
		*out += (char)(0xf0 | (code >> 18));
		*out += (char)(0x80 | ((code >> 12) & 0x3f));
		*out += (char)(0x80 | ((code >> 6) & 0x3f));
		*out += (char)(0x80 | (code & 0x3f));
	}
}
//--------------------------------------------------------------------------------------------------
// string
// Desc		: 文字列を読む
// Param	: 出力先
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Json::Parser::string(std::string *out)
{
	if (peek() != '"') {
		return (false);
	}
	mP++;
	while (mP < mEnd) {
		char c = *mP++;
		if (c == '"') {
			return (true);
		}
		if (c != '\\') {
			*out += c;
			continue;
		}
		c = peek();
		mP++;
		switch (c) {
		case '"':
		case '\\':
		case '/':	*out += c; break;
		case 'b':	*out += '\b'; break;
		case 'f':	*out += '\f'; break;
		case 'n':	*out += '\n'; break;
		case 'r':	*out += '\r'; break;
		case 't':	*out += '\t'; break;
		case 'u': {
			u32 code;
			if (!hex4(&code)) {
				return (false);
			}
			if ((code >= 0xd800) && (code < 0xdc00)) {		// 2つで1文字
				u32 low;
				if (!word("\\u") || !hex4(&low) || (low < 0xdc00) || (low > 0xdfff)) {
					return (false);
				}
				code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
			}
			putUtf8(out, code);
			break;
		}
		default:
			return (false);
		}
	}
	return (false);
}
//--------------------------------------------------------------------------------------------------
// value
// Desc		: 値を1つ読む
// Param	: 出力先
//			: 入れ子の深さ
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Json::Parser::value(Json *out, s32 depth)
{
	if (depth > DEPTH_MAX) {
		return (false);
	}
	skipSpace();
	char c = peek();
	if (c == '{') {
		out->mType = TYPE_OBJECT;
		mP++;
		skipSpace();
		if (word("}")) {
			return (true);
		}
		for (;;) {
			std::string key;
			skipSpace();
			if (!string(&key)) {
				return (false);
			}
			skipSpace();
			if (!word(":") || !value(&out->mObject[key], depth + 1)) {
				return (false);
			}
			skipSpace();
			if (word("}")) {
				return (true);
			}
			if (!word(",")) {
				return (false);
			}
		}
	}
	if (c == '[') {
		out->mType = TYPE_ARRAY;
		mP++;
		skipSpace();
		if (word("]")) {
			return (true);
		}
		for (;;) {
			out->mArray.push_back(Json());
			if (!value(&out->mArray.back(), depth + 1)) {
				return (false);
			}
			skipSpace();
			if (word("]")) {
				return (true);
			}
			if (!word(",")) {
				return (false);
			}
		}
	}
	if (c == '"') {
		out->mType = TYPE_STRING;
		return (string(&out->mString));
	}
	if (word("true")) {
		out->mType = TYPE_BOOL;
		out->mNumber = 1.0;
		return (true);
	}
	if (word("false")) {
		out->mType = TYPE_BOOL;
		return (true);
	}
	if (word("null")) {
		return (true);
	}

	// 数
	std::string text;
	while ((mP < mEnd) && (strchr("+-.0123456789eE", *mP) != nullptr) && (*mP != '\0')) {
		text += *mP++;
	}
	char *last;
	out->mType = TYPE_NUMBER;
	out->mNumber = strtod(text.c_str(), &last);
	return (!text.empty() && (*last == '\0'));
}
//--------------------------------------------------------------------------------------------------
// Json
// Desc		: コンストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
Json::Json()
{
	mType = TYPE_NULL;
	mNumber = 0.0;
}
//--------------------------------------------------------------------------------------------------
// parse
// Desc		: 文字列を読む
// Param	: 出力先
//			: 文字列
//			: バイト数
// Return	: 読めれば true
//--------------------------------------------------------------------------------------------------
bool Json::parse(Json *out, const char *text, size_t size)
{
	Parser parser(text, text + size);
	if (!parser.value(out, 0)) {
		return (false);
	}
	parser.skipSpace();
	return (parser.isEnd());
}
//--------------------------------------------------------------------------------------------------
// operator[]
// Desc		: 名前で、中の値を取る
// Param	: 名前
// Return	: 値。なければ、空の値
//--------------------------------------------------------------------------------------------------
const Json &Json::operator[](const char *key) const
{
	auto it = mObject.find(key);
	return ((it == mObject.end()) ? sNull : it->second);
}
//--------------------------------------------------------------------------------------------------
// operator[]
// Desc		: 番号で、中の値を取る
// Param	: 番号
// Return	: 値。なければ、空の値
//--------------------------------------------------------------------------------------------------
const Json &Json::operator[](size_t index) const
{
	return ((index < mArray.size()) ? mArray[index] : sNull);
}
//--------------------------------------------------------------------------------------------------
// has
// Desc		: その名前の値があるか
// Param	: 名前
// Return	: あれば true
//--------------------------------------------------------------------------------------------------
bool Json::has(const char *key) const
{
	return (mObject.find(key) != mObject.end());
}
//--------------------------------------------------------------------------------------------------
// size
// Desc		: 配列の長さ
// Param	: なし
// Return	: 長さ。配列でなければ 0
//--------------------------------------------------------------------------------------------------
size_t Json::size() const
{
	return (mArray.size());
}
//--------------------------------------------------------------------------------------------------
// number
// Desc		: 数
// Param	: なかったときの値
// Return	: 数
//--------------------------------------------------------------------------------------------------
double Json::number(double def) const
{
	return ((mType == TYPE_NUMBER) ? mNumber : def);
}
//--------------------------------------------------------------------------------------------------
// integer
// Desc		: 整数
// Param	: なかったときの値
// Return	: 整数。範囲の外なら、なかったときの値
//--------------------------------------------------------------------------------------------------
s32 Json::integer(s32 def) const
{
	return (((mType == TYPE_NUMBER) && (mNumber >= -2147483648.0) && (mNumber <= 2147483647.0)) ? (s32)mNumber : def);
}
//--------------------------------------------------------------------------------------------------
// boolean
// Desc		: 真偽
// Param	: なし
// Return	: true か false
//--------------------------------------------------------------------------------------------------
bool Json::boolean() const
{
	return ((mType == TYPE_BOOL) && (mNumber != 0.0));
}
//--------------------------------------------------------------------------------------------------
// string
// Desc		: 文字列
// Param	: なし
// Return	: 文字列。なければ空
//--------------------------------------------------------------------------------------------------
const std::string &Json::string() const
{
	return ((mType == TYPE_STRING) ? mString : sEmpty);
}
