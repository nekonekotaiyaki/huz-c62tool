//--------------------------------------------------------------------------------------------------
// File		: json.h
// Desc		: JSON を読む。glTF に要る分だけ
//--------------------------------------------------------------------------------------------------
#ifndef	__MODELCONV_JSON_H__
#define	__MODELCONV_JSON_H__

#include "common.h"
#include <map>
#include <string>
#include <vector>

class Json {
public:
	enum TYPE { TYPE_NULL, TYPE_BOOL, TYPE_NUMBER, TYPE_STRING, TYPE_ARRAY, TYPE_OBJECT };

	Json();

	// 文字列を読む。読めなければ false
	static bool parse(Json *out, const char *text, size_t size);

	// ないものを読むと、空の値が返る。続けて読んでも落ちない
	const Json &operator[](const char *key) const;
	const Json &operator[](size_t index) const;
	const Json &operator[](int index) const { return ((*this)[(size_t)index]); }	// 0 が、名前のない文字列と取り違えられないように
	bool has(const char *key) const;
	size_t size() const;
	double number(double def = 0.0) const;
	s32 integer(s32 def = -1) const;
	bool boolean() const;
	const std::string &string() const;

private:
	class Parser;

	TYPE						mType;
	double						mNumber;
	std::string					mString;
	std::vector<Json>			mArray;
	std::map<std::string, Json>	mObject;
};

#endif	// __MODELCONV_JSON_H__
