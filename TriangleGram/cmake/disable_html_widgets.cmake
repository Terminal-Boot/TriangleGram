function(tdesktop_reject_html_widgets root)
set(_widget_schema "${root}/TriangleGram/SourceFiles/mtproto/scheme/api.tl")
if (NOT EXISTS "${_widget_schema}")
    message(FATAL_ERROR "Cannot verify that HTML widgets are disabled: MTProto schema is missing.")
endif()
if (NOT CMAKE_SCRIPT_MODE_FILE)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_widget_schema}")
endif()
foreach(_widget_path
    "TriangleGram/SourceFiles/history/view/media/history_view_html_widget.cpp"
    "TriangleGram/SourceFiles/tgw/tgw_runtime.cpp"
    "TriangleGram/cmake/lib_quickjs.cmake"
    "TriangleGram/cmake/lib_litehtml.cmake"
    "TriangleGram/cmake/lib_widget_renderer.cmake"
    "TriangleGram/cmake/lib_widget_sandbox.cmake"
    "TriangleGram/ThirdParty/twidget/CMakeLists.txt"
    "TriangleGram/ThirdParty/widget-sandbox/CMakeLists.txt")
    if (EXISTS "${root}/${_widget_path}")
        message(FATAL_ERROR "HTML widgets are prohibited: ${_widget_path} is present.")
    endif()
endforeach()
file(READ "${root}/TriangleGram/CMakeLists.txt" _widget_build_content)
if (_widget_build_content MATCHES "(lib_quickjs|lib_litehtml|lib_widget_renderer|lib_widget_sandbox|history_view_html_widget|tgw/tgw_)")
    message(FATAL_ERROR "HTML widget runtime or renderer cannot be linked into TriangleGram.")
endif()
endfunction()

if (NOT CMAKE_SCRIPT_MODE_FILE)
    get_filename_component(_tdesktop_guard_root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
    tdesktop_reject_html_widgets("${_tdesktop_guard_root}")
endif()
