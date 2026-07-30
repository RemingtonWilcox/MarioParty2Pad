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
    set(RT64_SOURCE_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/Zelda64Recomp/lib/rt64"
        CACHE PATH "Path to the pinned RT64 checkout")
    if(NOT EXISTS "${RT64_SOURCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing RT64 checkout at ${RT64_SOURCE_DIR}; initialize "
            "upstream/Zelda64Recomp/lib/rt64 recursively first")
    endif()
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated/rsp/aspMain.cpp")
        message(FATAL_ERROR
            "Missing generated/rsp/aspMain.cpp; run RSPRecomp with "
            "recomp/aspMain.us.toml first")
    endif()

    set(RT64_STATIC ON CACHE BOOL "" FORCE)
    set(RT64_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory("${RT64_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/rt64")

    add_executable(MarioPartyPad
        src/desktop/rt64_renderer.cpp
        src/desktop/sdl_platform.cpp
        src/desktop/main.cpp
        generated/rsp/aspMain.cpp
        src/runtime/huprc_fibers.cpp
        src/runtime/audio_task_bridge.cpp
        src/runtime/register_overlays.cpp
        src/runtime/runtime_bridges.cpp
    )

    target_include_directories(MarioPartyPad PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/generated/RecompiledFuncs"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/N64Recomp/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/ultramodern/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/librecomp/include"
        "${RT64_SOURCE_DIR}/src"
        "${RT64_SOURCE_DIR}/src/contrib"
        "${RT64_SOURCE_DIR}/src/contrib/D3D12MemoryAllocator/include"
        "${RT64_SOURCE_DIR}/src/contrib/D3D12MemoryAllocator/src"
        "${RT64_SOURCE_DIR}/src/contrib/dxc/inc"
        "${RT64_SOURCE_DIR}/src/contrib/hlslpp/include"
        "${RT64_SOURCE_DIR}/src/contrib/imgui"
        "${RT64_SOURCE_DIR}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/include"
        "${RT64_SOURCE_DIR}/src/contrib/nativefiledialog-extended/src/include"
        "${RT64_SOURCE_DIR}/src/contrib/Vulkan-Headers/include"
        "${RT64_SOURCE_DIR}/src/contrib/VulkanMemoryAllocator/include"
        "${CMAKE_BINARY_DIR}/rt64/src"
    )

    target_compile_definitions(MarioPartyPad PRIVATE
        NOMINMAX
    )

    target_link_directories(MarioPartyPad PRIVATE
        "${RT64_SOURCE_DIR}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64"
    )

    target_link_libraries(MarioPartyPad PRIVATE
        MarioPartyRecompiledCode
        rt64
        dbghelp
        user32
    )

    add_custom_command(TARGET MarioPartyPad POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${RT64_SOURCE_DIR}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64/SDL2.dll"
            "${RT64_SOURCE_DIR}/src/contrib/dxc/bin/x64/dxcompiler.dll"
            "${RT64_SOURCE_DIR}/src/contrib/dxc/bin/x64/dxil.dll"
            "$<TARGET_FILE_DIR:MarioPartyPad>"
    )
endif()
