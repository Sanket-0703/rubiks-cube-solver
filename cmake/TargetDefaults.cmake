# rcs_configure_target(<target>): the settings every target of ours gets — warnings, and
# coverage instrumentation when RCS_COVERAGE is on. Dependencies never get these.

set(RCS_WARNING_FLAGS
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
    -Wsign-conversion
    -Wnon-virtual-dtor
    -Woverloaded-virtual
    -Wold-style-cast
    -Wcast-align
    -Wdouble-promotion
    -Wimplicit-fallthrough)

# gcc and clang 18 report `Struct{.a = 1}` when a field without a default is left out. Newer
# clangs (including Apple's) moved that into a flag of its own, off by default. Turn it on, so
# the Mac build finds the problem instead of Linux CI.
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-Wmissing-designated-field-initializers RCS_HAS_DESIGNATED_FIELD_WARNING)
if(RCS_HAS_DESIGNATED_FIELD_WARNING)
    list(APPEND RCS_WARNING_FLAGS -Wmissing-designated-field-initializers)
endif()

if(RCS_COVERAGE AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "RCS_COVERAGE uses clang's source-based coverage; build with clang.")
endif()

function(rcs_configure_target target)
    target_compile_options(${target} PRIVATE ${RCS_WARNING_FLAGS})
    if(RCS_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE -Werror)
    endif()

    if(RCS_COVERAGE)
        target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(${target} PRIVATE -fprofile-instr-generate)
    endif()
endfunction()
