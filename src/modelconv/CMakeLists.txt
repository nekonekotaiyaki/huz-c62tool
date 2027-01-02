# src/modelconv/CMakeLists.txt

# 実行ファイル 
add_executable(modelconv
	main.cpp
	json.h
	json.cpp
	vecmath.h
	vecmath.cpp
	glb.h
	glb.cpp
	strip.h
	strip.cpp
	model.h
	model.cpp
	motion.h
	motion.cpp
	output.h
	output.cpp
)

target_include_directories(modelconv PRIVATE
	${CMAKE_SOURCE_DIR}/src/common
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(modelconv PRIVATE
	argtable3
)
