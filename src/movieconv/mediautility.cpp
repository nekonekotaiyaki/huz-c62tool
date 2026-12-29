//--------------------------------------------------------------------------------------------------
// File		: mediautility.cpp
// Desc		: メディア操作ユーティリティ 
//--------------------------------------------------------------------------------------------------
#include "mediautility.h"
#include <stdio.h>
#include <stdarg.h>
#include <windows.h>

// Async用の構造体 
struct EXECCMDASYNC_DATA {
	s32	result;
	MediaUtility *parent;
};

// スレッド処理 
static DWORD WINAPI ThreadFunc(void *param);
static DWORD WINAPI ThreadFunc(void *param)
{
	EXECCMDASYNC_DATA *data = (EXECCMDASYNC_DATA*)param;
	data->result = data->parent->executeCommand();
	return (0);
}


//--------------------------------------------------------------------------------------------------
// MediaUnitlity
// Desc		: コンストラクタ 
// Param	: 実行ファイル名 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
MediaUtility::MediaUtility(const char *name)
{
	char path[MAX_PATH];

	// 実行ファイル 
	mName = std::string(name) + ".exe";

	// フルパスにする 
	if (SearchPath(NULL, mName.c_str(), NULL, MAX_PATH, path, NULL)) {
		mName = std::string(path);

		// 見つけた場所をDLL検索パスに登録
		char *lastSlash = strrchr(path, '\\');
		if (lastSlash) {
			*lastSlash = '\0';
			SetDllDirectory(path);
		}
	}

	// カレントパスを取得しておく  
	GetCurrentDirectory(MAX_PATH, path);
	mCurrDir = std::string(path);
}
//--------------------------------------------------------------------------------------------------
// ~MediaUtility
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
MediaUtility::~MediaUtility()
{
}
//--------------------------------------------------------------------------------------------------
// isReady
// Desc		: 実行ファイルの実行が成功するかどうか 
// Param	: なし 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool MediaUtility::isReady()
{
	clearParameters();
	return (startProcess());
}

//--------------------------------------------------------------------------------------------------
// startProcess
// Desc		: 実行する 
// Param	: なし 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool MediaUtility::startProcess()
{
	SECURITY_ATTRIBUTES sa = {};
	sa.nLength = sizeof(sa);
	sa.bInheritHandle = TRUE;
	sa.lpSecurityDescriptor = nullptr;

	// パイプ 
	HANDLE hOutRead, hOutWrite;
	CreatePipe(&hOutRead, &hOutWrite, &sa, 0);
	SetHandleInformation(hOutRead, HANDLE_FLAG_INHERIT, 0);

	// stdout
	HANDLE hNull = CreateFile(
		"NUL",
		GENERIC_WRITE,
		FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL);

	PROCESS_INFORMATION pi = {};
	STARTUPINFO si = {};
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = hNull;
	si.hStdError = hOutWrite;
	si.hStdInput = hNull;

	// 使わない 
	// ここで閉じないとだめ 
	CloseHandle(hOutWrite);

	// 実行 
	std::string cmdLine = ParameterListToCommandLine();
	//fprintf(stdout, "%s %s\n", mName.c_str(), cmdLine.c_str());
	BOOL r = CreateProcess(
		mName.c_str(),
		cmdLine.data(),
		nullptr,
		nullptr,
		TRUE,
		0,
		nullptr,
		mCurrDir.c_str(),
		&si,
		&pi);

	// 起動できなかった 
	if (!r) {
		fprintf(stderr, "failed to CreateProcess: %lu: %s\n", GetLastError(), mName.c_str());
		return (false);
	}

	// stderrを読み取る 
	char buff[4096];
	DWORD bytes;
	while (ReadFile(hOutRead, buff, sizeof(buff)-1, &bytes, NULL) && (bytes > 0)) {
		buff[bytes] = '\0';
		fprintf(stderr, "%s", buff);
	}

	// パイプ関連のストリーム破棄 
	CloseHandle(hNull);
	CloseHandle(hOutRead);

	// 終了待ち 
	WaitForSingleObject(pi.hProcess, INFINITE);
	{
		DWORD exitCode = 0;
		GetExitCodeProcess(pi.hProcess, &exitCode);
		r = ((s32)exitCode >= 0);
	}
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	return (r);
}
//--------------------------------------------------------------------------------------------------
// executeCommand
// Desc		: systemから直接実行 
// Param	: なし 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool MediaUtility::executeCommand()
{
	// CreateProcessでは動作しなかった。。。
	// 原因がよくわからないのでsystemから呼ぶ処理を追加した（現実逃避） 

	std::string cmdLine = ParameterListToCommandLine();
	std::string cmd = mName + " " + cmdLine;
	s32 result = system(cmd.c_str());
	return (result == 0);
}
//--------------------------------------------------------------------------------------------------
// executeCommandAsync
// Desc		: 非同期コマンド実行 
// Param	: インターバルタイム 
//			: コールバック 
//			: コールバックパラメータ 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool MediaUtility::executeCommandAsync(
	s32 interval, bool (*intervalCallback)(void*), void *intervalParam)
{
	// system() を呼ぶブロック処理は別スレッド
	EXECCMDASYNC_DATA data = {0, this};
	HANDLE h = CreateThread(nullptr, 0, ThreadFunc, &data, 0, nullptr);

    // コールバックで進捗確認
	// 失敗して先に終わることもあるので、スレッドの終わりも見る 
	bool finished = false;
	while (!finished) {
		finished = (WaitForSingleObject(h, interval) == WAIT_OBJECT_0);
		bool result = intervalCallback(intervalParam);
		if (result) {
			break;
		}
	}

	// スレッド終了待ち
	WaitForSingleObject(h, INFINITE);
	CloseHandle(h);

	// 結果を返す 
	return (data.result == 0);
}

//--------------------------------------------------------------------------------------------------
// addParameter
// Desc		: 実行パラメータ追加 
// Param	: フォーマット 
//			: 引数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MediaUtility::addParameter(const char *format, ...)
{
	char buff[2048];
	va_list ap;
	va_start(ap, format);
	vsprintf(buff, format, ap);
	va_end(ap);
	mParameters.push_back(std::string(buff));
}

//--------------------------------------------------------------------------------------------------
// clearParameters
// Desc		: パラメータをクリアする 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MediaUtility::clearParameters()
{
	mParameters.clear();
}
//--------------------------------------------------------------------------------------------------
// deleteFile
// Desc		: ファイルを削除する 
// Param	: ファイル名 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MediaUtility::deleteFile(const char *name)
{
	DeleteFile(name);
}
//--------------------------------------------------------------------------------------------------
// createDirectory
// Desc		: カレントにディレクトリを作成する 
// Param	: ディレクトリ名 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool MediaUtility::createDirectory(const char *name)
{
	std::string path = mCurrDir + "\\" + std::string(name);
	if (!DirectoryExists(path.c_str())) {
		return (CreateDirectory(path.c_str(), NULL));
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// deleteDirectory
// Desc		: ディレクトリを削除する 
// Param	: ディレクトリ名 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool MediaUtility::deleteDirectory(const char *name)
{
	std::string path = mCurrDir + "\\" + std::string(name);
	if (DirectoryExists(path.c_str())) {
		std::string searchPath = path + "\\*";
		WIN32_FIND_DATA data;
		HANDLE hFind = FindFirstFile(searchPath.c_str(), &data);
		if (hFind == INVALID_HANDLE_VALUE) {
			return (false);
		}

		// 中のファイルを削除 
		do {
			std::string filename = std::string(data.cFileName);
			if ((filename == ".") || (filename == "..")) {
				continue;
			}

			std::string filePath = path + "\\" + filename;
			if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
				deleteDirectory(filePath.c_str());
			}
			else {
				DeleteFile(filePath.c_str());
			}
		} while (FindNextFile(hFind, &data));

		// 閉じ 
		FindClose(hFind);

		// ディレクトリを削除 
		RemoveDirectory(path.c_str());
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// findFiles
// Desc		: ディレクトリ内のファイルを検索する 
// Param	: 収納先コンテナ 
//			: ディレクトリ名 
//			: ワイルドカード 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool MediaUtility::findFiles(std::vector<std::string> &files, const char *name, const char *wildcard)
{
	std::string path = mCurrDir + "\\" + std::string(name);
	if (DirectoryExists(path.c_str())) {
		std::string path2 = path + "\\" + std::string(wildcard);
		WIN32_FIND_DATA data;
		HANDLE hFind = FindFirstFile(path2.c_str(), &data);
		if (hFind == INVALID_HANDLE_VALUE) {
			return (false);
		}

		// 中のファイルを削除 
		do {
			std::string filename = std::string(data.cFileName);
			if ((filename == ".") || (filename == "..")) {
				continue;
			}

			std::string filePath = path + "\\" + filename;
			if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
				files.push_back(filePath);
			}

		} while (FindNextFile(hFind, &data));

		// 閉じ 
		FindClose(hFind);
		return (true);
	}
	return (false);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// ParameterListToCommaneLine
// Desc		: パラメータリストを文字列に変換する 
// Param	: なし 
// Return	: 文字列 
//--------------------------------------------------------------------------------------------------
std::string MediaUtility::ParameterListToCommandLine() 
{
	std::string cmdLine;
	s32 n = (s32)mParameters.size();
	for (s32 i = 0; i < n; i++) {
		cmdLine += mParameters[i];
		if (i < (n-1)) {
			cmdLine += ' ';
		}
	}
	return (cmdLine);
}
//--------------------------------------------------------------------------------------------------
// DirectoryExists
// Desc		: ディレクトリの存在を確認する 
// Param	: パス 
// Return	: 真偽 
//--------------------------------------------------------------------------------------------------
bool MediaUtility::DirectoryExists(const char *path)
{
	DWORD attr = GetFileAttributes(path);
	return ((attr != INVALID_FILE_ATTRIBUTES) && (attr & FILE_ATTRIBUTE_DIRECTORY));
}

