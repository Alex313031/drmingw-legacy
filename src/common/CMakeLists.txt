add_library (common STATIC
    compat.cpp
    log.cpp
    minidump.cpp
    symbols.cpp
)

target_link_libraries (common PRIVATE
    psapi
    version
)
