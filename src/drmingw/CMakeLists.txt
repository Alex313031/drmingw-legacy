include(CPack)

add_executable (drmingw WIN32
    dialog.cpp
    main.cpp
    notice.cpp
    resource.rc
)

# windres doesn't report the headers it includes, so say which has the version
set_source_files_properties (resource.rc PROPERTIES
    OBJECT_DEPENDS ${CMAKE_BINARY_DIR}/include/package_version.h
)

target_compile_definitions (drmingw PRIVATE
    PACKAGE="DrMingw"
)

target_include_directories (drmingw PRIVATE
    ${CMAKE_SOURCE_DIR}/thirdparty/getoptW
)

set_property (TARGET drmingw APPEND_STRING PROPERTY LINK_FLAGS " -municode")

target_link_libraries (drmingw
    debugger
    common
    getoptW
    mgwhelp_implib
)

install (TARGETS drmingw RUNTIME DESTINATION bin)
