//--------------------------------------------------------------------------------------------------
// File		: mediautility.h
// Desc		: メディア操作ユーティリティ 
//--------------------------------------------------------------------------------------------------
#ifndef	__MEDIA_UTILITY_H__
#define	__MEDIA_UTILITY_H__

#include "common.h"
#include <string>
#include <vector>

class MediaUtility {
public:
	MediaUtility(const char *name);
	virtual ~MediaUtility();
	bool isReady();
	bool startProcess();
	bool executeCommand();
	bool executeCommandAsync(s32 interval, bool (*intervalCallback)(void*), void *intervalParam);
	void addParameter(const char *format, ...);
	void clearParameters();
	void deleteFile(const char *name);
	bool createDirectory(const char *name);
	bool deleteDirectory(const char *name);
	bool findFiles(std::vector<std::string> &files, const char *name, const char *wildcard);

private:
	std::string ParameterListToCommandLine();
	bool DirectoryExists(const char *path);

	std::string	mName;
	std::string	mCurrDir;
	std::vector<std::string>	mParameters;
};


#endif	// __MEDIA_UTILITY_H__
