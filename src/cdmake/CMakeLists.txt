# src/cdmake/CMakeLists.txt

# 実行ファイル 
add_executable(cdmake
	main.cpp
	cdeinf.h
	cdeinf.cpp
	cderegist.h
	cderegist.cpp
	cdelayout.h
	cdelayout.cpp
	cdewriter.h
	cdewriter.cpp
)
target_include_directories(cdmake PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(cdmake PRIVATE
	argtable3
)
