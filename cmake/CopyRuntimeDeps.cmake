# CopyRuntimeDeps.cmake
#
# mario.exe links against SDL2, SDL2_image and Imath, which on MSYS2 live in
# C:/msys64/mingw64/bin alongside a pile of transitive dependencies (libpng,
# zlib, libwebp, ...). Rather than hard-coding that list, ask ldd what the
# binary actually needs and copy each of those DLLs next to the executable.
#
# Invoked as a POST_BUILD step:  cmake -DEXE=<path> -P CopyRuntimeDeps.cmake

if(NOT DEFINED EXE)
    message(FATAL_ERROR "CopyRuntimeDeps.cmake requires -DEXE=<path to exe>")
endif()

get_filename_component(EXE_DIR "${EXE}" DIRECTORY)

find_program(LDD_EXE NAMES ldd)
if(NOT LDD_EXE)
    message(STATUS "ldd not found -- skipping runtime DLL copy. "
                   "Run the game from an MSYS2 shell instead.")
    return()
endif()

execute_process(
    COMMAND "${LDD_EXE}" "${EXE}"
    OUTPUT_VARIABLE LDD_OUTPUT
    ERROR_VARIABLE  LDD_ERROR
    RESULT_VARIABLE LDD_RESULT)

if(NOT LDD_RESULT EQUAL 0)
    message(STATUS "ldd failed (${LDD_RESULT}): ${LDD_ERROR}")
    return()
endif()

string(REPLACE "\n" ";" LDD_LINES "${LDD_OUTPUT}")

set(COPIED 0)
foreach(line IN LISTS LDD_LINES)
    # MSYS2's ldd prints POSIX paths, e.g.
    #   "  SDL2.dll => /c/msys64/mingw64/bin/SDL2.dll (0x...)"
    # so match any path ending in .dll rather than assuming a drive letter.
    if(NOT line MATCHES "=>[ \t]+([^ \t]+\\.dll)")
        continue()
    endif()
    set(DLL_PATH "${CMAKE_MATCH_1}")

    # Only copy DLLs that came from the MSYS2 installation. Everything else is
    # a Windows system library (ntdll, KERNEL32, ...) that is always present.
    if(NOT DLL_PATH MATCHES "msys64")
        continue()
    endif()

    # Translate the MSYS2 mount form "/c/msys64/..." into "C:/msys64/...",
    # which is what CMake's file operations expect on Windows.
    if(DLL_PATH MATCHES "^/([a-zA-Z])/(.*)$")
        set(DLL_PATH "${CMAKE_MATCH_1}:/${CMAKE_MATCH_2}")
    endif()

    get_filename_component(DLL_NAME "${DLL_PATH}" NAME)
    set(DLL_DEST "${EXE_DIR}/${DLL_NAME}")

    execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                            "${DLL_PATH}" "${DLL_DEST}"
                    RESULT_VARIABLE COPY_RESULT
                    OUTPUT_QUIET ERROR_QUIET)
    if(COPY_RESULT EQUAL 0)
        math(EXPR COPIED "${COPIED} + 1")
    endif()
endforeach()

message(STATUS "Copied ${COPIED} runtime DLL(s) into ${EXE_DIR}")
