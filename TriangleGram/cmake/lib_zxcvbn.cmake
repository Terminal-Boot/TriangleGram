

add_library(lib_zxcvbn STATIC)
init_target(lib_zxcvbn "(external)")

add_library(desktop-app::lib_zxcvbn ALIAS lib_zxcvbn)

set(zxcvbn_loc ${third_party_loc}/zxcvbn)
set(zxcvbn_gen ${CMAKE_CURRENT_BINARY_DIR}/zxcvbn_gen)

if (MSVC)
    add_library(lib_zxcvbn_warnings_off INTERFACE)
    target_compile_options(lib_zxcvbn_warnings_off
    INTERFACE
        /W0
        /WX-)
endif()

set(zxcvbn_words
    words-eng_wiki.txt
    words-female.txt
    words-male.txt
    words-passwd.txt
    words-surname.txt
    words-tv_film.txt
)
list(TRANSFORM zxcvbn_words PREPEND ${zxcvbn_loc}/)

add_executable(zxcvbn_dictgen ${zxcvbn_loc}/dict-generate.cpp)
init_target(zxcvbn_dictgen "(codegen)")
target_compile_features(zxcvbn_dictgen PRIVATE cxx_std_11)
if (MSVC)
    target_link_libraries(zxcvbn_dictgen PRIVATE lib_zxcvbn_warnings_off)
else()
    target_compile_options(zxcvbn_dictgen PRIVATE -w)
endif()

add_executable(zxcvbn_translit
    ${src_loc}/_other/zxcvbn_translit.cpp
    ${src_loc}/ui/passcode_strength_translit.cpp
)
init_target(zxcvbn_translit "(codegen)")
target_include_directories(zxcvbn_translit PRIVATE ${src_loc})

set(zxcvbn_translit_words ru_50k.txt uk_50k.txt)
set(zxcvbn_latin_words)
foreach (name ${zxcvbn_translit_words})
    string(REGEX REPLACE "\\.txt$" "-latin.txt" latin_name ${name})
    add_custom_command(
        OUTPUT ${zxcvbn_gen}/${latin_name}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${zxcvbn_gen}
        COMMAND zxcvbn_translit ${res_loc}/zxcvbn/${name} ${zxcvbn_gen}/${latin_name}
        DEPENDS zxcvbn_translit ${res_loc}/zxcvbn/${name}
        COMMENT "Transliterating zxcvbn ${name}"
        VERBATIM
    )
    list(APPEND zxcvbn_latin_words ${zxcvbn_gen}/${latin_name})
endforeach()

set(zxcvbn_dict_inputs ${zxcvbn_words} ${zxcvbn_latin_words})
list(LENGTH zxcvbn_dict_inputs zxcvbn_dict_input_count)
set(zxcvbn_dict_input_ceiling 9)
if (zxcvbn_dict_input_count GREATER ${zxcvbn_dict_input_ceiling})
    message(FATAL_ERROR "zxcvbn dictionary generator combines at most ${zxcvbn_dict_input_ceiling} input lists (pinned dict-generate.cpp FileInfo InInfo[10]); this build has ${zxcvbn_dict_input_count}.")
endif()

add_custom_command(
    OUTPUT ${zxcvbn_gen}/dict-src.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${zxcvbn_gen}
    COMMAND zxcvbn_dictgen -o ${zxcvbn_gen}/dict-src.h ${zxcvbn_words} ${zxcvbn_latin_words}
    DEPENDS zxcvbn_dictgen ${zxcvbn_words} ${zxcvbn_latin_words}
    COMMENT "Generating zxcvbn dict-src.h"
    VERBATIM
)

file(CONFIGURE OUTPUT ${zxcvbn_gen}/stdafx.h
    CONTENT "/* Empty: upstream zxcvbn.c does #ifdef _WIN32 #include \"stdafx.h\" and ships no such header. */\n" @ONLY)

nice_target_sources(lib_zxcvbn ${zxcvbn_loc}
PRIVATE
    zxcvbn.c
    zxcvbn.h
)

target_sources(lib_zxcvbn PRIVATE ${zxcvbn_gen}/dict-src.h)

target_include_directories(lib_zxcvbn
PUBLIC
    ${zxcvbn_loc}
PRIVATE
    ${zxcvbn_gen}
)

target_compile_definitions(lib_zxcvbn PUBLIC ZXCVBN_DETAIL_LEN=100)

if (LINUX)
    target_link_libraries(lib_zxcvbn PUBLIC m)
endif()

if (MSVC)
    target_link_libraries(lib_zxcvbn PRIVATE lib_zxcvbn_warnings_off)
else()
    target_compile_options(lib_zxcvbn PRIVATE -w)
endif()
