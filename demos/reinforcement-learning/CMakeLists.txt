foreach(SHADER_STAGE "vertex" "fragment")
  add_custom_command(
    OUTPUT "shaders/${SHADER_STAGE}.spv"
    COMMAND slangc -profile spirv_1_0 -O3 -o "shaders/${SHADER_STAGE}.spv"
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER_STAGE}.slang"
    MAIN_DEPENDENCY "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER_STAGE}.slang"
    VERBATIM)
  set(OTHER_DEPENDS)
endforeach()

add_executable(reinforcement-learning)

target_sources(
  reinforcement-learning
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
          "${CMAKE_CURRENT_BINARY_DIR}/shaders/vertex.spv"
          "${CMAKE_CURRENT_BINARY_DIR}/shaders/fragment.spv")

add_warnings(reinforcement-learning)
enable_clang_tidy(reinforcement-learning)
enable_iwyu(reinforcement-learning)
target_link_libraries(reinforcement-learning PRIVATE vulkan-renderer)

target_compile_definitions(reinforcement-learning
                           PRIVATE DEMO_BUILD_DIR="${CMAKE_CURRENT_BINARY_DIR}")
