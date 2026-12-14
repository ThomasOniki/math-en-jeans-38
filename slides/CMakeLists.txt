file(GLOB_RECURSE MEJ_SLIDES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.adoc")

file(COPY "src/images" DESTINATION "html")
set(BUILT_SLIDES "html/images")

foreach(file IN LISTS MEJ_SLIDES)
  cmake_path(RELATIVE_PATH file BASE_DIRECTORY
             "${CMAKE_CURRENT_SOURCE_DIR}/src" OUTPUT_VARIABLE relative)
  cmake_path(REMOVE_EXTENSION relative)
  cmake_path(REMOVE_EXTENSION relative)
  cmake_path(GET relative FILENAME relative_name)
  cmake_path(REMOVE_FILENAME relative OUTPUT_VARIABLE relative_dir)

  list(APPEND BUILT_SLIDES "html/${relative}.html" "pdf/${relative}.pdf")

  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/html/${relative_dir}"
       "${CMAKE_CURRENT_BINARY_DIR}/pdf/${relative_dir}")

  add_custom_command(
    OUTPUT "pdf/${relative}.pdf"
    COMMAND asciidoctor-pdf -r asciidoctor-pdf-mathjax -o "${relative_name}.pdf"
            "${file}"
    MAIN_DEPENDENCY "${file}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pdf/${relative_dir}"
    VERBATIM)
  add_custom_command(
    OUTPUT "html/${relative}.html"
    COMMAND asciidoctor -o "${relative_name}.html" "${file}"
    MAIN_DEPENDENCY "${file}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/html/${relative_dir}"
    VERBATIM)
endforeach()

add_custom_target(slides ALL DEPENDS "${BUILT_SLIDES}")
