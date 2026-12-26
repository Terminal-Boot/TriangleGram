add_executable(test_media_limits EXCLUDE_FROM_ALL ${CMAKE_CURRENT_LIST_DIR}/../tests/security/media_limits_test.cpp)
init_non_host_target(test_media_limits "(tests)")
target_include_directories(test_media_limits PRIVATE ${third_party_loc}/kimageformats/src/imageformats ${libs_loc}/local/include)
target_compile_definitions(test_media_limits PRIVATE JXL_STATIC_DEFINE JXL_THREADS_STATIC_DEFINE JXL_CMS_STATIC_DEFINE LIBHEIF_STATIC_BUILD QT_STATICPLUGIN)
target_link_libraries(test_media_limits PRIVATE desktop-app::external_qt_static_plugins_kimageformats desktop-app::external_qt)
set_target_properties(test_media_limits PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test_media_limits)

add_executable(test_cable_crypto EXCLUDE_FROM_ALL
    ${CMAKE_CURRENT_LIST_DIR}/../tests/security/cable_crypto_test.cpp
    ${src_loc}/webauthn/cable_core.cpp)
init_non_host_target(test_cable_crypto "(tests)")
target_include_directories(test_cable_crypto PRIVATE ${src_loc})
target_link_libraries(test_cable_crypto PRIVATE desktop-app::external_openssl)
set_target_properties(test_cable_crypto PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test_cable_crypto)
