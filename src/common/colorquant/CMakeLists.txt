# src/common/colorquant/CMakeLists.txt

# colorquantライブラリ 
add_library(colorquant STATIC
	colorquant.h
	colorquant.cpp
)

# パスを通す 
target_include_directories(colorquant PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)


