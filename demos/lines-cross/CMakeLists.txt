foreach(SHADER_STAGE "vertex" "fragment")
  add_custom_command(
    OUTPUT "shaders/${SHADER_STAGE}.spv"
    COMMAND slangc -profile spirv_1_0 -O3 -o "shaders/${SHADER_STAGE}.spv"
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER_STAGE}.slang"
    MAIN_DEPENDENCY "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER_STAGE}.slang"
    VERBATIM)
  set(OTHER_DEPENDS)
endforeach()

add_executable(lines-cross)

target_sources(
  lines-cross
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
          "${CMAKE_CURRENT_BINARY_DIR}/shaders/vertex.spv"
          "${CMAKE_CURRENT_BINARY_DIR}/shaders/fragment.spv")

add_warnings(lines-cross)
enable_clang_tidy(lines-cross)
enable_iwyu(lines-cross)
target_link_libraries(lines-cross PRIVATE vulkan-renderer)

target_compile_definitions(lines-cross
                           PRIVATE DEMO_BUILD_DIR="${CMAKE_CURRENT_BINARY_DIR}")
