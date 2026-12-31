force_debug ()

add_executable (sample
    sample.cpp
)
target_link_libraries (sample PRIVATE exchndl_implib)

# Next to exchndl.dll, which it loads, and not as a target, which a stripped
# install would strip of the debug information that it is there to show
install (PROGRAMS $<TARGET_FILE:sample> DESTINATION bin)

install (FILES sample.cpp DESTINATION sample)
install (FILES sample.mak DESTINATION sample RENAME Makefile)
