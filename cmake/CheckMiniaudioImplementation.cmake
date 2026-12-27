file(GLOB_RECURSE source_files LIST_DIRECTORIES FALSE
    "${CMAKE_CURRENT_LIST_DIR}/../src/*"
    "${CMAKE_CURRENT_LIST_DIR}/../include/*"
    "${CMAKE_CURRENT_LIST_DIR}/../examples/*"
    "${CMAKE_CURRENT_LIST_DIR}/../tests/*"
)

set(definition_count 0)
foreach(source IN LISTS source_files)
    file(STRINGS "${source}" definitions
        REGEX "^[ \t]*#[ \t]*define[ \t]+MINIAUDIO_IMPLEMENTATION([ \t]|$)"
    )
    if(definitions)
        if(NOT source MATCHES "/src/core/io/miniaudio_impl\\.c$")
            message(FATAL_ERROR "Unexpected MINIAUDIO_IMPLEMENTATION definition in ${source}")
        endif()
        list(LENGTH definitions count)
        math(EXPR definition_count "${definition_count} + ${count}")
    endif()
endforeach()

if(NOT definition_count EQUAL 1)
    message(FATAL_ERROR "Expected one MINIAUDIO_IMPLEMENTATION definition, found ${definition_count}")
endif()
