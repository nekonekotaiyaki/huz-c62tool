# src/audioconv/CMakeLists.txt

# 実行ファイル 
add_executable(audioconv
	main.cpp
	resampler.h
	resampler.cpp
	adpcmenc.h
	adpcmenc.cpp
	cmd_common.h
	cmd_common.cpp
	cmd_adp.h
	cmd_adp.cpp
	cmd_pcm.h
	cmd_pcm.cpp
)
target_include_directories(audioconv PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(audioconv PRIVATE
	argtable3
	samplerate
	adp
	wavreader
)

