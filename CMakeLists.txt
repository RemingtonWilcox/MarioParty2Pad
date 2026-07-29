cmake_minimum_required(VERSION 3.24)

project(MarioPartyPad LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/CMakeLists.txt")
    message(FATAL_ERROR "Missing upstream/N64ModernRuntime; run the bootstrap steps in README.md")
endif()

file(GLOB MARIO_PARTY_RECOMPILED_C CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/generated/RecompiledFuncs/*.c")
file(GLOB MARIO_PARTY_RECOMPILED_CXX CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/generated/RecompiledFuncs/*.cpp")

if(NOT MARIO_PARTY_RECOMPILED_C)
    message(FATAL_ERROR "No generated functions found; prepare the ELF and run N64Recomp first")
endif()

add_subdirectory(upstream/N64ModernRuntime)

add_library(MarioPartyRecompiledCode STATIC
    ${MARIO_PARTY_RECOMPILED_C}
    ${MARIO_PARTY_RECOMPILED_CXX}
)

target_include_directories(MarioPartyRecompiledCode PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/generated/RecompiledFuncs"
    "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/N64Recomp/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/ultramodern/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/librecomp/include"
)

if(MSVC)
    target_compile_options(MarioPartyRecompiledCode PRIVATE
        /FS      # serialize writes to the target PDB during parallel builds
        /wd4100  # unreferenced formal parameter
        /wd4189  # initialized but unreferenced local
        /wd4244  # narrowing conversion mirrors N64 register semantics
    )
else()
    target_compile_options(MarioPartyRecompiledCode PRIVATE
        -fno-strict-aliasing
        -Wno-unused-variable
        -Wno-unused-parameter
        -Wno-implicit-function-declaration
    )
endif()

target_link_libraries(MarioPartyRecompiledCode PUBLIC
    librecomp
    ultramodern
)

if(WIN32)
    add_executable(MarioPartyPad
        src/desktop/main.cpp
        src/runtime/huprc_fibers.cpp
        src/runtime/register_overlays.cpp
        src/runtime/runtime_bridges.cpp
    )

    target_include_directories(MarioPartyPad PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/generated/RecompiledFuncs"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/N64Recomp/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/ultramodern/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/librecomp/include"
    )

    target_compile_definitions(MarioPartyPad PRIVATE
        NOMINMAX
    )

    target_link_libraries(MarioPartyPad PRIVATE
        MarioPartyRecompiledCode
        dbghelp
        user32
    )
endif()
