set(OTHER_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/constants.inl")
foreach(SHADER_STAGE "compute" "vertex" "fragment")
  add_custom_command(
    OUTPUT "shaders/${SHADER_STAGE}.spv"
    COMMAND slangc -profile spirv_1_0 -O3 -o "shaders/${SHADER_STAGE}.spv"
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER_STAGE}.slang"
    MAIN_DEPENDENCY "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER_STAGE}.slang"
    DEPENDS "${OTHER_DEPENDS}"
    VERBATIM)
  set(OTHER_DEPENDS)
endforeach()

add_executable(brute-force)

target_sources(
  brute-force
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
          "${CMAKE_CURRENT_SOURCE_DIR}/src/constants.inl"
          "${CMAKE_CURRENT_BINARY_DIR}/shaders/compute.spv"
          "${CMAKE_CURRENT_BINARY_DIR}/shaders/vertex.spv"
          "${CMAKE_CURRENT_BINARY_DIR}/shaders/fragment.spv")

add_warnings(brute-force)
enable_clang_tidy(brute-force)
enable_iwyu(brute-force)
target_link_libraries(brute-force PRIVATE vulkan-renderer)

target_compile_definitions(brute-force
                           PRIVATE DEMO_BUILD_DIR="${CMAKE_CURRENT_BINARY_DIR}")
