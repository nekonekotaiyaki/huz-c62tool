# src/common/wavreader/CMakeLists.txt

# adpライブラリ 
add_library(wavreader STATIC
	wavreader.h
	wavreader.cpp
)

# パスを通す 
target_include_directories(wavreader PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)

