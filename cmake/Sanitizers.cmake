# Global sanitizer flags, from RCS_SANITIZERS (a list such as "address;undefined" or "thread").
# Applied with add_compile_options so every target created afterwards, including fetched
# dependencies, is instrumented: mixing instrumented and plain code gives false reports.

if(NOT RCS_SANITIZERS)
    return()
endif()

if("address" IN_LIST RCS_SANITIZERS AND "thread" IN_LIST RCS_SANITIZERS)
    message(FATAL_ERROR "AddressSanitizer and ThreadSanitizer cannot be combined; use two presets.")
endif()

list(JOIN RCS_SANITIZERS "," _rcs_sanitize)
message(STATUS "Sanitizers: ${_rcs_sanitize}")

add_compile_options(
    -fsanitize=${_rcs_sanitize}
    # Sanitized code is very slow without optimisation. -O1 is what the sanitizers' documentation
    # recommends: much faster, with stack traces that are still readable thanks to the next two.
    -O1
    -fno-omit-frame-pointer
    -fno-optimize-sibling-calls
    # Stop at the first report instead of printing it and carrying on, so CI fails.
    -fno-sanitize-recover=all)
add_link_options(-fsanitize=${_rcs_sanitize})

# With a sanitizer and optimisation together, GCC 14 wrongly reports its own std::regex as
# uninitialized. Only sanitizer builds lose this warning.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-Wno-maybe-uninitialized)
endif()
