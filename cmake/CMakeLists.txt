
add_subdirectory(external)
if (DESKTOP_APP_USE_ALLOCATION_TRACER)
    add_subdirectory(linux_allocation_tracer)
endif()
if (WIN32 AND (QT_VERSION LESS 6 OR DESKTOP_APP_WIN7_BASELINE))
    add_subdirectory(win_directx_helper)
endif()
