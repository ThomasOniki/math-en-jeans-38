file(GLOB_RECURSE PRESENTATION_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.adoc")

foreach(file IN LISTS PRESENTATION_SOURCES)
  cmake_path(RELATIVE_PATH file BASE_DIRECTORY
             "${CMAKE_CURRENT_SOURCE_DIR}/src" OUTPUT_VARIABLE relative)
  list(APPEND PRESENTATION_OUTPUTS "${relative}.pdf")

  add_custom_command(
    OUTPUT "${relative}.pdf"
    COMMAND asciidoctor-pdf -r asciidoctor-pdf-mathjax -o "${relative}.pdf"
            "${file}"
    MAIN_DEPENDENCY "${file}"
    VERBATIM)
endforeach()

add_custom_target(presentation ALL DEPENDS "${PRESENTATION_OUTPUTS}")
