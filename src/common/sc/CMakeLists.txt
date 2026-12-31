# src/common/sc/CMakeLists.txt

# シェーダーコンパイラー。ビルドのときだけ使うので、bin/ には置かない
add_executable(sc
	main.cpp
)
set_target_properties(sc PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

# リンク
target_link_libraries(sc PRIVATE
	d3dcompiler_47
)

# add_shader ターゲット シェーダー(.csh) 変数名
# シェーダーをコンパイルして、ビルドのフォルダーに <シェーダー>.h を作る。ターゲットから、その名前で #include できる
function(add_shader target shader variable)
	set(output ${CMAKE_CURRENT_BINARY_DIR}/${shader}.h)
	add_custom_command(
		OUTPUT ${output}
		COMMAND sc ${output} ${variable} ${CMAKE_CURRENT_SOURCE_DIR}/${shader}
		DEPENDS sc ${CMAKE_CURRENT_SOURCE_DIR}/${shader}
		COMMENT "compiling ${shader}..."
	)
	target_sources(${target} PRIVATE ${output})
	target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
endfunction()
