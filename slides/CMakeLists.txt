file(GLOB_RECURSE MEJ_SLIDES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.adoc")

foreach(file IN LISTS MEJ_SLIDES)
  cmake_path(RELATIVE_PATH file BASE_DIRECTORY
             "${CMAKE_CURRENT_SOURCE_DIR}/src" OUTPUT_VARIABLE relative)
  list(APPEND BUILT_SLIDES "${relative}.pdf")

  add_custom_command(
    OUTPUT "${relative}.pdf"
    COMMAND asciidoctor-pdf -r asciidoctor-pdf-mathjax -o "${relative}.pdf"
            "${file}"
    MAIN_DEPENDENCY "${file}"
    VERBATIM)
endforeach()

add_custom_target(slides ALL DEPENDS "${BUILT_SLIDES}")
