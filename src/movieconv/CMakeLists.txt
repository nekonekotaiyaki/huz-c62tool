# src/movieconv/CMakeLists.txt

# 実行ファイル 
add_executable(movieconv
	main.cpp
	mediautility.h
	mediautility.cpp
	simplebmp.h
	simplebmp.cpp
	bmpscaler.h
	bmpscaler.cpp
	rmpvenc.h
	rmpvenc.cpp
	mixenc.h
	mixenc.cpp
	cmd_common.h
	cmd_common.cpp
	cmd_adp.h
	cmd_adp.cpp
	cmd_rmpv.h
	cmd_rmpv.cpp
	cmd_mix.h
	cmd_mix.cpp
)
target_include_directories(movieconv PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(movieconv PRIVATE
	argtable3
	wavreader
)
