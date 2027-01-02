cmake_minimum_required(VERSION 3.15)
project(libplist C CXX)

option(BUILD_TOOLS "Build tools." ON)
option(BUILD_CYTHON "Build Python bindings using Cython (if Cython and Python are found)." ON)
option(BUILD_SHARED_LIBS "Build shared libraries" ON)
option(BUILD_STATIC_LIBS "Also build static libraries when building shared libraries." ON)
option(ENABLE_DEBUG "Build debug message output code." OFF)
option(ENABLE_SANITIZERS "Build libplist with sanitizers." OFF)
option(BUILD_FUZZERS "Build fuzzers (implies ENABLE_SANITIZERS, requires clang)." OFF)

include(GNUInstallDirs)
include(CheckCCompilerFlag)
include(CheckFunctionExists)
include(CheckSymbolExists)
include(CheckStructHasMember)
include(TestBigEndian)
include(CMakePushCheckState)

# Version: same source as autotools (git-version-gen, or .tarball-version in a release tarball)
execute_process(
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/git-version-gen"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE PACKAGE_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT PACKAGE_VERSION)
    set(PACKAGE_VERSION "0")
endif()

# Library version: derived from LIBPLIST_SO_VERSION (CURRENT:REVISION:AGE) in configure.ac
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/configure.ac" LIBPLIST_SO_VERSION_LINE
    REGEX "^LIBPLIST_SO_VERSION=[0-9]+:[0-9]+:[0-9]+")
if(NOT LIBPLIST_SO_VERSION_LINE MATCHES "=([0-9]+):([0-9]+):([0-9]+)")
    message(FATAL_ERROR "Could not determine LIBPLIST_SO_VERSION from configure.ac")
endif()
set(SO_CURRENT ${CMAKE_MATCH_1})
set(SO_REVISION ${CMAKE_MATCH_2})
set(SO_AGE ${CMAKE_MATCH_3})
math(EXPR SO_MAJOR "${SO_CURRENT} - ${SO_AGE}")
# same layout libtool uses for ELF: libplist-2.0.so.<current-age>.<age>.<revision>
set(SO_VERSION_FULL "${SO_MAJOR}.${SO_AGE}.${SO_REVISION}")
# same values libtool uses for Mach-O
math(EXPR SO_COMPAT "${SO_MAJOR} + 1")
set(SO_MACHO_COMPAT "${SO_COMPAT}.0.0")
set(SO_MACHO_CURRENT "${SO_COMPAT}.${SO_REVISION}.0")

# config.h (equivalent of what configure generates)
check_function_exists(strdup HAVE_STRDUP)
check_function_exists(strndup HAVE_STRNDUP)
check_function_exists(strerror HAVE_STRERROR)
check_function_exists(gmtime_r HAVE_GMTIME_R)
check_function_exists(localtime_r HAVE_LOCALTIME_R)
check_function_exists(timegm HAVE_TIMEGM)
check_function_exists(strptime HAVE_STRPTIME)
check_function_exists(memmem HAVE_MEMMEM)
check_symbol_exists(getrandom "sys/random.h" HAVE_GETRANDOM)
check_symbol_exists(arc4random_buf "stdlib.h" HAVE_ARC4RANDOM_BUF)
check_struct_has_member("struct tm" tm_gmtoff time.h HAVE_TM_TM_GMTOFF)
check_struct_has_member("struct tm" tm_zone time.h HAVE_TM_TM_ZONE)
test_big_endian(IS_BIG_ENDIAN)
if(IS_BIG_ENDIAN)
    set(__BIG_ENDIAN__ 1)
else()
    set(__LITTLE_ENDIAN__ 1)
endif()

set(PLIST_C_WARNING_FLAGS)
if(NOT MSVC)
    check_c_compiler_flag(-fvisibility=hidden HAVE_FVISIBILITY)
    foreach(flag
        -Wall -Wextra -Wredundant-decls -Wshadow -Wpointer-arith -Wwrite-strings
        -Wswitch-default -Wno-unused-parameter -Wno-strict-aliasing)
        string(MAKE_C_IDENTIFIER "HAVE_C_FLAG${flag}" flagvar)
        check_c_compiler_flag(${flag} ${flagvar})
        if(${flagvar})
            list(APPEND PLIST_C_WARNING_FLAGS ${flag})
        endif()
    endforeach()
    if(ENABLE_DEBUG)
        list(APPEND PLIST_C_WARNING_FLAGS -g)
    endif()
endif()
if(ENABLE_DEBUG)
    set(DEBUG 1)
endif()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/config.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/config.h"
)

# Sanitizers/fuzzers: same flags as configure --with-sanitizers/--with-fuzzers
if(BUILD_FUZZERS)
    set(ENABLE_SANITIZERS ON)
    if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
        message(WARNING "building fuzzers requires clang (continuing anyway)")
    endif()
endif()
if(ENABLE_SANITIZERS)
    function(plist_check_flag flag result)
        cmake_push_check_state()
        set(CMAKE_REQUIRED_FLAGS "${flag}")
        string(MAKE_C_IDENTIFIER "HAVE_SAN${flag}" var)
        check_c_compiler_flag("${flag}" ${var})
        cmake_pop_check_state()
        set(${result} ${${var}} PARENT_SCOPE)
    endfunction()

    set(SANITIZER_FLAGS)
    plist_check_flag(-fsanitize=address HAVE_ASAN)
    if(HAVE_ASAN)
        list(APPEND SANITIZER_FLAGS -fsanitize=address)
        plist_check_flag("-fsanitize=address -fsanitize-address-use-after-scope" HAVE_ASAN_SCOPE)
        if(HAVE_ASAN_SCOPE)
            list(APPEND SANITIZER_FLAGS -fsanitize-address-use-after-scope)
        endif()
    endif()
    plist_check_flag(-fsanitize=undefined HAVE_UBSAN)
    if(HAVE_UBSAN)
        list(APPEND SANITIZER_FLAGS -fsanitize=undefined)
    endif()
    if(NOT SANITIZER_FLAGS)
        message(FATAL_ERROR "compiler doesn't support -fsanitize=address nor -fsanitize=undefined")
    endif()

    # modern libFuzzer rejects the legacy -fsanitize-coverage flags, use fuzzer-no-link instead
    set(PLIST_FUZZER_MODERN FALSE)
    if(BUILD_FUZZERS)
        plist_check_flag(-fsanitize=fuzzer-no-link HAVE_FUZZER_NO_LINK)
        if(HAVE_FUZZER_NO_LINK)
            set(PLIST_FUZZER_MODERN TRUE)
            list(APPEND SANITIZER_FLAGS -fsanitize=fuzzer-no-link)
        endif()
    endif()

    if(NOT PLIST_FUZZER_MODERN)
        set(SAN_COV_FLAGS)
        foreach(cov trace-pc-guard trace-cmp edge)
            plist_check_flag(-fsanitize-coverage=${cov} HAVE_SANCOV_${cov})
            if(HAVE_SANCOV_${cov})
                list(APPEND SAN_COV_FLAGS ${cov})
            endif()
        endforeach()
        if(SAN_COV_FLAGS)
            string(REPLACE ";" "," SAN_COV_FLAGS "${SAN_COV_FLAGS}")
            list(APPEND SANITIZER_FLAGS -fsanitize-coverage=${SAN_COV_FLAGS})
        else()
            message(WARNING "No sanitizer coverage supported by compiler")
        endif()
    endif()

    set(SANITIZER_COMPILE_FLAGS -O1)
    plist_check_flag(-fno-omit-frame-pointer HAVE_NO_OMIT_FP)
    if(HAVE_NO_OMIT_FP)
        list(APPEND SANITIZER_COMPILE_FLAGS -fno-omit-frame-pointer)
    endif()
    plist_check_flag(-gline-tables-only HAVE_GLINE_TABLES)
    if(HAVE_GLINE_TABLES)
        list(APPEND SANITIZER_COMPILE_FLAGS -gline-tables-only)
    else()
        list(APPEND SANITIZER_COMPILE_FLAGS -g)
    endif()
    if(BUILD_FUZZERS)
        list(APPEND SANITIZER_COMPILE_FLAGS -DFUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION)
    endif()

    add_compile_options(${SANITIZER_COMPILE_FLAGS} ${SANITIZER_FLAGS})
    add_link_options(${SANITIZER_FLAGS})
endif()

set(LIBCNARY_SOURCE
    libcnary/node.c
    libcnary/node_list.c
)

set(LIBPLIST_SOURCE
    src/base64.c
    src/bytearray.c
    src/hashtable.c
    src/ptrarray.c
    src/time64.c
    src/common.c
    src/xplist.c
    src/bplist.c
    src/jsmn.c
    src/jplist.c
    src/oplist.c
    src/out-default.c
    src/out-plutil.c
    src/out-limd.c
    src/plist.c
)

set(LIBPLISTPP_SOURCE
    src/Node.cpp
    src/Structure.cpp
    src/Array.cpp
    src/Boolean.cpp
    src/Data.cpp
    src/Date.cpp
    src/Dictionary.cpp
    src/Integer.cpp
    src/Key.cpp
    src/Real.cpp
    src/String.cpp
    src/Uid.cpp
)

set(DEFINITIONS -DHAVE_CONFIG_H)

if(WIN32)
    list(APPEND DEFINITIONS -D_CRT_SECURE_NO_WARNINGS)
endif()

macro(plist_setup_target tgt is_static)
    target_include_directories(${tgt} PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_include_directories(${tgt} PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/libcnary/include"
        "${CMAKE_CURRENT_LIST_DIR}/src"
    )
    target_compile_definitions(${tgt} PRIVATE ${DEFINITIONS})
    if(${is_static})
        target_compile_definitions(${tgt} PUBLIC LIBPLIST_STATIC)
    endif()
    target_compile_options(${tgt} PRIVATE ${PLIST_C_WARNING_FLAGS})
    # like autotools, only hide symbols in the C library; the C++ wrapper exports everything
    if(HAVE_FVISIBILITY)
        target_compile_options(${tgt} PRIVATE $<$<COMPILE_LANGUAGE:C>:-fvisibility=hidden>)
    endif()
    if(NOT ${is_static} AND NOT WIN32)
        set_target_properties(${tgt} PROPERTIES
            VERSION ${SO_VERSION_FULL}
            SOVERSION ${SO_MAJOR}
        )
        if(APPLE)
            set_target_properties(${tgt} PROPERTIES
                MACHO_COMPATIBILITY_VERSION ${SO_MACHO_COMPAT}
                MACHO_CURRENT_VERSION ${SO_MACHO_CURRENT}
            )
        endif()
    endif()
endmacro()

if(BUILD_SHARED_LIBS)
    set(PLIST_MAIN_IS_STATIC FALSE)
else()
    set(PLIST_MAIN_IS_STATIC TRUE)
endif()

add_library(libplist ${LIBPLIST_SOURCE} ${LIBCNARY_SOURCE})
plist_setup_target(libplist ${PLIST_MAIN_IS_STATIC})
set_target_properties(libplist PROPERTIES OUTPUT_NAME plist-2.0)
# PLIST_API only exports symbols from a Windows DLL when DLL_EXPORT is set (libtool does the same)
if(WIN32 AND NOT PLIST_MAIN_IS_STATIC)
    target_compile_definitions(libplist PRIVATE DLL_EXPORT)
endif()
if(UNIX)
    target_link_libraries(libplist PRIVATE m)
endif()

add_library(libplist++ ${LIBPLISTPP_SOURCE})
plist_setup_target(libplist++ ${PLIST_MAIN_IS_STATIC})
target_link_libraries(libplist++ PUBLIC libplist)
set_target_properties(libplist++ PROPERTIES OUTPUT_NAME plist++-2.0)
# the C++ classes have no export macros, so export everything (MinGW already does)
if(MSVC AND NOT PLIST_MAIN_IS_STATIC)
    set_target_properties(libplist++ PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

set(PLIST_TARGETS libplist libplist++)

if(MINGW AND BUILD_SHARED_LIBS)
    set_target_properties(libplist libplist++ PROPERTIES IMPORT_SUFFIX ".dll.a")
endif()

# like autotools, also build static libraries next to the shared ones
if(BUILD_SHARED_LIBS AND BUILD_STATIC_LIBS)
    # With MSVC the static library would clash with the DLL import library (both .lib).
    # MinGW names them differently (.dll.a vs .a), so no suffix is needed there.
    if(MSVC)
        set(PLIST_STATIC_SUFFIX "-static")
    else()
        set(PLIST_STATIC_SUFFIX "")
    endif()

    add_library(libplist_static STATIC ${LIBPLIST_SOURCE} ${LIBCNARY_SOURCE})
    plist_setup_target(libplist_static TRUE)
    set_target_properties(libplist_static PROPERTIES OUTPUT_NAME plist-2.0${PLIST_STATIC_SUFFIX})
    if(UNIX)
        target_link_libraries(libplist_static PRIVATE m)
    endif()

    add_library(libplist++_static STATIC ${LIBPLISTPP_SOURCE})
    plist_setup_target(libplist++_static TRUE)
    target_link_libraries(libplist++_static PUBLIC libplist_static)
    set_target_properties(libplist++_static PROPERTIES OUTPUT_NAME plist++-2.0${PLIST_STATIC_SUFFIX})

    list(APPEND PLIST_TARGETS libplist_static libplist++_static)
endif()

install(TARGETS ${PLIST_TARGETS} EXPORT unofficial-libplist)

install(
    EXPORT unofficial-libplist
    FILE unofficial-libplist-config.cmake
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/unofficial-libplist"
    NAMESPACE unofficial::libplist::
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/plist"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)

set(PACKAGE_NAME libplist)
set(prefix "")
set(exec_prefix "\${prefix}")
set(libdir "\${prefix}/lib")
set(includedir "\${prefix}/include")

foreach(PLIST_PKGCONFIG libplist-2.0.pc libplist++-2.0.pc)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/src/${PLIST_PKGCONFIG}.in"
        "${CMAKE_CURRENT_BINARY_DIR}/${PLIST_PKGCONFIG}"
        @ONLY
    )
    install(
        FILES "${CMAKE_CURRENT_BINARY_DIR}/${PLIST_PKGCONFIG}"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig"
    )
endforeach()

# plistutil is needed by the tests, so it is always defined, but only built by default with BUILD_TOOLS
add_executable(plistutil "tools/plistutil.c")
target_include_directories(plistutil PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(plistutil PRIVATE -DHAVE_CONFIG_H)
target_link_libraries(plistutil PRIVATE libplist)
set_target_properties(plistutil PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
if(BUILD_TOOLS)
    install(
        TARGETS plistutil
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
    install(
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/docs/plistutil.1"
        DESTINATION "${CMAKE_INSTALL_MANDIR}/man1"
    )
    if(NOT WIN32)
        install(CODE "
            file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\")
            execute_process(COMMAND \${CMAKE_COMMAND} -E create_symlink plistutil
                \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/plist2json\")
        ")
    endif()
else()
    set_target_properties(plistutil PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

# Tests: 'make check' builds the test programs and runs them through CTest.
# The test scripts expect the programs in <builddir>/test and plistutil in <builddir>/tools.
enable_testing()

set(PLIST_TEST_PROGRAMS)
function(plist_add_test_program name source)
    add_executable(${name} EXCLUDE_FROM_ALL "test/${source}")
    target_link_libraries(${name} PRIVATE ${ARGN})
    target_compile_definitions(${name} PRIVATE -DHAVE_CONFIG_H)
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/test")
    set(PLIST_TEST_PROGRAMS ${PLIST_TEST_PROGRAMS} ${name} PARENT_SCOPE)
endfunction()

plist_add_test_program(plist_test plist_test.c libplist)
plist_add_test_program(plist_test++ plist_test++.cpp libplist++)
plist_add_test_program(clone_test++ clone_test++.cpp libplist++)
plist_add_test_program(assign_test++ assign_test++.cpp libplist++)
plist_add_test_program(insert_test++ insert_test++.cpp libplist++)
plist_add_test_program(lookup_test++ lookup_test++.cpp libplist++)
plist_add_test_program(remove_test++ remove_test++.cpp libplist++)
plist_add_test_program(remove_node_test++ remove_node_test++.cpp libplist++)
plist_add_test_program(integer_set_test integer_set.c libplist)
plist_add_test_program(json_integer_test json_integer.c libplist)
plist_add_test_program(ostep_empty_string_test ostep_empty_string.c libplist)
plist_add_test_program(json_real_test json_real.c libplist)
plist_add_test_program(date_val_test date_val.c libplist)
plist_add_test_program(locale_real_test locale_real.c libplist)
plist_add_test_program(dict_key_rename_test dict_key_rename.c libplist)
plist_add_test_program(unicode_escape_test unicode_escape.c libplist)
plist_add_test_program(plist_btest plist_btest.c libplist)
plist_add_test_program(plist_jtest plist_jtest.c libplist)
plist_add_test_program(plist_otest plist_otest.c libplist)
plist_add_test_program(xml_behavior_test xml_behavior_test.c libplist)
plist_add_test_program(bplist_behavior_test bplist_behavior_test.c libplist)

# plist_cmp uses the libcnary node API directly, which the library does not export
plist_add_test_program(plist_cmp plist_cmp.c libplist)
target_sources(plist_cmp PRIVATE ${LIBCNARY_SOURCE})
target_include_directories(plist_cmp PRIVATE "${CMAKE_CURRENT_LIST_DIR}/libcnary/include")

# every test/*.test script is a test (same set as TESTS in test/Makefile.am)
file(GLOB PLIST_TEST_SCRIPTS CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/test"
    "${CMAKE_CURRENT_SOURCE_DIR}/test/*.test")
list(SORT PLIST_TEST_SCRIPTS)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/test")
foreach(script ${PLIST_TEST_SCRIPTS})
    string(REGEX REPLACE "\\.test$" "" testname "${script}")
    add_test(
        NAME ${testname}
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test/${script}"
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/test"
    )
    set_tests_properties(${testname} PROPERTIES
        ENVIRONMENT "top_srcdir=${CMAKE_CURRENT_SOURCE_DIR};top_builddir=${CMAKE_BINARY_DIR}"
    )
endforeach()

add_custom_target(check
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    DEPENDS plistutil ${PLIST_TEST_PROGRAMS}
    USES_TERMINAL
)

# API documentation: 'make docs' (equivalent of the autotools docs target)
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
    set(PACKAGE ${PACKAGE_NAME})
    set(VERSION ${PACKAGE_VERSION})
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/doxygen.cfg.in" "${CMAKE_BINARY_DIR}/doxygen.cfg" @ONLY)
    # generated files go to the build directory; the remaining paths are relative to the source dir
    file(APPEND "${CMAKE_BINARY_DIR}/doxygen.cfg"
        "\nOUTPUT_DIRECTORY = ${CMAKE_BINARY_DIR}/docs\n"
        "INPUT = include/plist/plist.h ${CMAKE_BINARY_DIR}/docs/README.doxygen.md\n"
        "USE_MDFILE_AS_MAINPAGE = ${CMAKE_BINARY_DIR}/docs/README.doxygen.md\n")
    add_custom_command(
        OUTPUT "${CMAKE_BINARY_DIR}/docs/README.doxygen.md"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/docs"
        COMMAND awk "/## Table of Contents/{while(getline && $0 != \"\"){}{print \"[TOC]\"}}1"
            "${CMAKE_CURRENT_SOURCE_DIR}/README.md" > "${CMAKE_BINARY_DIR}/docs/README.doxygen.md"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
        VERBATIM
    )
    file(GLOB PLIST_PUBLIC_HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/include/plist/*.h")
    add_custom_target(docs
        COMMAND ${CMAKE_COMMAND} -E remove_directory "${CMAKE_BINARY_DIR}/docs/html"
        COMMAND ${DOXYGEN_EXECUTABLE} "${CMAKE_BINARY_DIR}/doxygen.cfg"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        DEPENDS "${CMAKE_BINARY_DIR}/docs/README.doxygen.md" ${PLIST_PUBLIC_HEADERS}
        COMMENT "Generating API documentation with doxygen"
        VERBATIM
    )
endif()

# Fuzzers: 'make fuzz' builds them and replays the corpora (equivalent of fuzz/test-fuzzers.sh)
if(BUILD_FUZZERS)
    if(TARGET libplist_static)
        set(PLIST_FUZZ_LIB libplist_static)
    else()
        set(PLIST_FUZZ_LIB libplist)
    endif()

    function(plist_add_fuzzer name seed_globs)
        add_executable(${name}_fuzzer "fuzz/${name}_fuzzer.cc")
        target_link_libraries(${name}_fuzzer PRIVATE ${PLIST_FUZZ_LIB})
        target_compile_options(${name}_fuzzer PRIVATE -fsanitize=fuzzer)
        target_link_options(${name}_fuzzer PRIVATE -fsanitize=fuzzer)
        set_target_properties(${name}_fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/fuzz")

        # corpus: seed files from the test data plus the checked in corpus/crash/leak files
        set(corpus "${CMAKE_BINARY_DIR}/fuzz/${name}-input")
        file(MAKE_DIRECTORY "${corpus}")
        set(seeds)
        foreach(g ${seed_globs}
                "fuzz/${name}-input/*" "fuzz/${name}-crashes/*" "fuzz/${name}-leaks/*")
            file(GLOB found "${CMAKE_CURRENT_SOURCE_DIR}/${g}")
            list(APPEND seeds ${found})
        endforeach()
        if(seeds)
            file(COPY ${seeds} DESTINATION "${corpus}")
        endif()

        add_test(
            NAME fuzz_${name}
            COMMAND ${name}_fuzzer "${corpus}"
                "-dict=${CMAKE_CURRENT_SOURCE_DIR}/fuzz/${name}.dict" -max_len=65536 -runs=10000
        )
    endfunction()

    plist_add_fuzzer(xplist "test/data/*.plist")
    plist_add_fuzzer(bplist "test/data/*.bplist")
    plist_add_fuzzer(jplist "test/data/*.json")
    plist_add_fuzzer(oplist "test/data/*.ostep;test/data/test.strings")

    add_custom_target(fuzz
        COMMAND ${CMAKE_CTEST_COMMAND} -R "^fuzz_" --output-on-failure
        DEPENDS xplist_fuzzer bplist_fuzzer jplist_fuzzer oplist_fuzzer
        USES_TERMINAL
    )
endif()

# Python bindings (Cython)
if(BUILD_CYTHON)
    find_program(CYTHON_EXECUTABLE NAMES cython cython3)
    find_package(Python3 3.0 COMPONENTS Interpreter Development.Module QUIET)
    if(CYTHON_EXECUTABLE AND Python3_FOUND)
        set(PLIST_CYTHON_C "${CMAKE_CURRENT_BINARY_DIR}/cython/plist.c")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/cython")
        add_custom_command(
            OUTPUT "${PLIST_CYTHON_C}"
            COMMAND "${CYTHON_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/cython"
                    -I "${CMAKE_CURRENT_SOURCE_DIR}/src" -o "${PLIST_CYTHON_C}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/cython/plist.pyx"
            DEPENDS cython/plist.pyx cython/plist.pxd
            VERBATIM
        )
        Python3_add_library(plist_cython MODULE
            "${PLIST_CYTHON_C}" cython/plist_util.c cython/plist_util.h)
        set_target_properties(plist_cython PROPERTIES OUTPUT_NAME plist C_VISIBILITY_PRESET default
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/cython")
        target_include_directories(plist_cython PRIVATE include src cython)
        target_compile_options(plist_cython PRIVATE -Wno-shadow -Wno-redundant-decls -Wno-switch-default
            -Wno-strict-aliasing -Wno-implicit-function-declaration)
        target_link_libraries(plist_cython PRIVATE libplist)
        set(PLIST_PYTHON_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/python${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR}/site-packages"
            CACHE STRING "Install directory for the Python module (relative to the install prefix).")
        install(TARGETS plist_cython LIBRARY DESTINATION "${PLIST_PYTHON_INSTALL_DIR}")
        install(FILES cython/plist.pxd DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/plist/cython")
    else()
        message(STATUS "Cython or Python3 development files not found, not building Python bindings")
    endif()
endif()

# 'uninstall' removes everything listed in install_manifest.txt, plus the plist2json symlink
if(NOT TARGET uninstall)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/uninstall.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/uninstall.cmake"
        @ONLY
    )
    add_custom_target(uninstall
        COMMAND ${CMAKE_COMMAND} -P "${CMAKE_CURRENT_BINARY_DIR}/uninstall.cmake"
        COMMENT "Uninstalling"
    )
endif()
