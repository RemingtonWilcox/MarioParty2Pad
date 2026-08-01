cmake_minimum_required(VERSION 3.24)

project(MarioPartyPad LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PARTYPAD_GAME "marioparty1" CACHE STRING
    "Game module to build: marioparty1 or marioparty2")
set_property(CACHE PARTYPAD_GAME PROPERTY STRINGS marioparty1 marioparty2)

if(PARTYPAD_GAME STREQUAL "marioparty2")
    set(PARTYPAD_GENERATED_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/generated/marioparty2")
    set(PARTYPAD_DESKTOP_TARGET MarioParty2Pad)
    set(PARTYPAD_RECOMPILED_FUNCTION_COUNT 52872)
    set(PARTYPAD_DEFAULT_BUNDLE_ID "com.remington.marioparty2pad")
    set(PARTYPAD_APP_NAME "Mario Party 2 Pad")
    set(PARTYPAD_GAME_DEFINITIONS
        PARTYPAD_MARIO_PARTY_2=1
        PARTYPAD_PROCESS_LIST_ADDRESS=0x800EB8ECU
        PARTYPAD_CURRENT_PROCESS_ADDRESS=0x800EB8F0U
        PARTYPAD_SCHEDULER_JUMP_BUFFER=0x800EB890U
        PARTYPAD_PROCESS_END_ADDRESS=0x8007D9A4U
        PARTYPAD_PROCESS_HEAP_FREE=HuMemMemoryFreePerm)
else()
    set(PARTYPAD_GENERATED_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/generated")
    set(PARTYPAD_DESKTOP_TARGET MarioPartyPad)
    set(PARTYPAD_RECOMPILED_FUNCTION_COUNT 27741)
    set(PARTYPAD_DEFAULT_BUNDLE_ID "com.remington.mariopartypad")
    set(PARTYPAD_APP_NAME "Mario Party Pad")
    set(PARTYPAD_GAME_DEFINITIONS)
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/CMakeLists.txt")
    message(FATAL_ERROR "Missing upstream/N64ModernRuntime; run the bootstrap steps in README.md")
endif()

file(GLOB MARIO_PARTY_RECOMPILED_C CONFIGURE_DEPENDS
    "${PARTYPAD_GENERATED_DIR}/RecompiledFuncs/*.c")
file(GLOB MARIO_PARTY_RECOMPILED_CXX CONFIGURE_DEPENDS
    "${PARTYPAD_GENERATED_DIR}/RecompiledFuncs/*.cpp")

if(NOT MARIO_PARTY_RECOMPILED_C)
    message(FATAL_ERROR "No generated functions found; prepare the ELF and run N64Recomp first")
endif()

add_subdirectory(upstream/N64ModernRuntime)

add_library(MarioPartyRecompiledCode STATIC
    ${MARIO_PARTY_RECOMPILED_C}
    ${MARIO_PARTY_RECOMPILED_CXX}
)

target_include_directories(MarioPartyRecompiledCode PRIVATE
    "${PARTYPAD_GENERATED_DIR}/RecompiledFuncs"
    "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/N64Recomp/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/ultramodern/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/librecomp/include"
)

if(MSVC)
    target_compile_options(MarioPartyRecompiledCode PRIVATE
        /MP8     # generated translation units are independent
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

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    enable_language(OBJCXX)
    enable_language(ASM)

    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-2.32.10
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(SDL2)

    set(RT64_SOURCE_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/Zelda64Recomp/lib/rt64"
        CACHE PATH "Path to the pinned RT64 checkout")
    set(RT64_STATIC ON CACHE BOOL "" FORCE)
    set(RT64_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(RT64_PREGENERATED_SHADER_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/build-rt64-ios-shaders"
        CACHE PATH "Host-generated RT64 iPhoneOS shader blobs" FORCE)
    add_subdirectory("${RT64_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/rt64-ios")

    set(MARIO_PARTY_PAD_BUNDLE_ID
        "${PARTYPAD_DEFAULT_BUNDLE_ID}"
        CACHE STRING "Bundle identifier for the personal iPad build")
    set(MARIO_PARTY_PAD_DEVELOPMENT_TEAM
        ""
        CACHE STRING "Apple Developer team used to sign the iPad app")
    set(MARIO_PARTY_PAD_VERSION "0.1.0"
        CACHE STRING "Short version for the iPad app")
    set(MARIO_PARTY_PAD_BUILD_NUMBER "1"
        CACHE STRING "Build number for the iPad app")

    add_executable(MarioPartyPadIOS MACOSX_BUNDLE
        src/ios/main.mm
        src/ios/game_runtime.cpp
        src/ios/rt64_renderer.cpp
        src/desktop/sdl_platform.cpp
        "${PARTYPAD_GENERATED_DIR}/rsp/aspMain.cpp"
        src/runtime/audio_task_bridge.cpp
        src/runtime/register_overlays.cpp
        src/runtime/runtime_bridges.cpp
        assets/AppIcon.xcassets
        src/ios/PrivacyInfo.xcprivacy
    )
    set_source_files_properties(assets/AppIcon.xcassets PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources)
    set_source_files_properties(src/ios/PrivacyInfo.xcprivacy PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources)

    add_library(MarioPartyHuPrcIOS STATIC
        src/runtime/arm64_context.S
        src/runtime/huprc_arm64.cpp
    )

    target_include_directories(MarioPartyHuPrcIOS PRIVATE
        "${PARTYPAD_GENERATED_DIR}/RecompiledFuncs"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/N64Recomp/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/librecomp/include"
    )
    target_compile_definitions(MarioPartyHuPrcIOS PRIVATE
        ${PARTYPAD_GAME_DEFINITIONS}
    )

    target_compile_definitions(MarioPartyPadIOS PRIVATE
        MARIO_PARTY_RECOMPILED_FUNCTION_COUNT=${PARTYPAD_RECOMPILED_FUNCTION_COUNT}
        ${PARTYPAD_GAME_DEFINITIONS}
    )

    target_include_directories(MarioPartyPadIOS PRIVATE
        "${PARTYPAD_GENERATED_DIR}/RecompiledFuncs"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/N64Recomp/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/ultramodern/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/librecomp/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/N64ModernRuntime/thirdparty/miniz"
        "${RT64_SOURCE_DIR}/src"
        "${RT64_SOURCE_DIR}/src/contrib"
        "${RT64_SOURCE_DIR}/src/contrib/D3D12MemoryAllocator/include"
        "${RT64_SOURCE_DIR}/src/contrib/D3D12MemoryAllocator/src"
        "${RT64_SOURCE_DIR}/src/contrib/dxc/inc"
        "${RT64_SOURCE_DIR}/src/contrib/hlslpp/include"
        "${RT64_SOURCE_DIR}/src/contrib/imgui"
        "${RT64_SOURCE_DIR}/src/contrib/Vulkan-Headers/include"
        "${RT64_SOURCE_DIR}/src/contrib/VulkanMemoryAllocator/include"
        "${CMAKE_BINARY_DIR}/rt64-ios/src"
    )

    target_link_libraries(MarioPartyPadIOS PRIVATE
        MarioPartyHuPrcIOS
        MarioPartyRecompiledCode
        rt64
        SDL2::SDL2-static
        "-framework UIKit"
        "-framework Foundation"
        "-framework UniformTypeIdentifiers"
    )

    set_target_properties(MarioPartyPadIOS PROPERTIES
        OUTPUT_NAME "${PARTYPAD_APP_NAME}"
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST
            "${CMAKE_CURRENT_SOURCE_DIR}/src/ios/Info.plist.in"
        XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
        XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC "YES"
        XCODE_ATTRIBUTE_DEVELOPMENT_TEAM
            "${MARIO_PARTY_PAD_DEVELOPMENT_TEAM}"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER
            "${MARIO_PARTY_PAD_BUNDLE_ID}"
        XCODE_ATTRIBUTE_MARKETING_VERSION
            "${MARIO_PARTY_PAD_VERSION}"
        XCODE_ATTRIBUTE_CURRENT_PROJECT_VERSION
            "${MARIO_PARTY_PAD_BUILD_NUMBER}"
        XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "2"
        XCODE_ATTRIBUTE_SUPPORTS_MACCATALYST "NO"
        XCODE_ATTRIBUTE_INSTALL_PATH "$(LOCAL_APPS_DIR)"
        XCODE_ATTRIBUTE_SKIP_INSTALL "NO"
        XCODE_GENERATE_SCHEME TRUE
    )
endif()

if(WIN32)
    set(RT64_SOURCE_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/upstream/Zelda64Recomp/lib/rt64"
        CACHE PATH "Path to the pinned RT64 checkout")
    if(NOT EXISTS "${RT64_SOURCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR
            "Missing RT64 checkout at ${RT64_SOURCE_DIR}; initialize "
            "upstream/Zelda64Recomp/lib/rt64 recursively first")
    endif()
    if(NOT EXISTS "${PARTYPAD_GENERATED_DIR}/rsp/aspMain.cpp")
        message(FATAL_ERROR
            "Missing generated/rsp/aspMain.cpp; run RSPRecomp with "
            "recomp/aspMain.us.toml first")
    endif()

    set(RT64_STATIC ON CACHE BOOL "" FORCE)
    set(RT64_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory("${RT64_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/rt64")
    if(MSVC)
        target_compile_options(rt64 PRIVATE /MP8 /FS)
    endif()

    add_executable(${PARTYPAD_DESKTOP_TARGET}
        src/desktop/rt64_renderer.cpp
        src/desktop/sdl_platform.cpp
        src/desktop/main.cpp
        "${PARTYPAD_GENERATED_DIR}/rsp/aspMain.cpp"
        src/runtime/huprc_fibers.cpp
        src/runtime/audio_task_bridge.cpp
        src/runtime/register_overlays.cpp
        src/runtime/runtime_bridges.cpp
    )

    target_include_directories(${PARTYPAD_DESKTOP_TARGET} PRIVATE
        "${PARTYPAD_GENERATED_DIR}/RecompiledFuncs"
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

    target_compile_definitions(${PARTYPAD_DESKTOP_TARGET} PRIVATE
        NOMINMAX
        ${PARTYPAD_GAME_DEFINITIONS}
    )

    target_link_directories(${PARTYPAD_DESKTOP_TARGET} PRIVATE
        "${RT64_SOURCE_DIR}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64"
    )

    target_link_libraries(${PARTYPAD_DESKTOP_TARGET} PRIVATE
        MarioPartyRecompiledCode
        rt64
        dbghelp
        user32
    )

    add_custom_command(TARGET ${PARTYPAD_DESKTOP_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${RT64_SOURCE_DIR}/src/contrib/mupen64plus-win32-deps/SDL2-2.26.3/lib/x64/SDL2.dll"
            "${RT64_SOURCE_DIR}/src/contrib/dxc/bin/x64/dxcompiler.dll"
            "${RT64_SOURCE_DIR}/src/contrib/dxc/bin/x64/dxil.dll"
            "$<TARGET_FILE_DIR:${PARTYPAD_DESKTOP_TARGET}>"
    )
endif()
