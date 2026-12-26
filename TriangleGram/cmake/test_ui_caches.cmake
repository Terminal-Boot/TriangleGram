add_executable(test_ui_caches EXCLUDE_FROM_ALL
    ${src_loc}/tests/test_ui_caches.cpp
    ${src_loc}/ui/rows_scroll_cache.cpp
)
init_non_host_target(test_ui_caches "(tests)")
target_precompile_headers(test_ui_caches PRIVATE <base/basic_types.h>)
target_include_directories(test_ui_caches PRIVATE ${src_loc})
target_link_libraries(test_ui_caches PRIVATE desktop-app::lib_base)
set_target_properties(test_ui_caches PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test_ui_caches
)
