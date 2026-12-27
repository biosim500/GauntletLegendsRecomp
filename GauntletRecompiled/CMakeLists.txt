cmake_minimum_required(VERSION 3.20)

project(GauntletRecompiled LANGUAGES C CXX RC)
set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-everything")
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-everything")
endif()
if (WIN32)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR")
endif()
if (CMAKE_VERSION VERSION_GREATER_EQUAL "3.24.0")
    cmake_policy(SET CMP0135 NEW)
endif()

# Assertion messages carry source paths: keep the local folder names out of the released executable.
if (CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC" AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    get_filename_component(REPO_ROOT "${CMAKE_SOURCE_DIR}/.." ABSOLUTE)
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/clang:-fmacro-prefix-map=${REPO_ROOT}=.>")
endif()

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Third-party code lives in the Zelda64Recomp checkout (rt64, N64ModernRuntime, concurrentqueue).
set(EXT_LIB ${CMAKE_SOURCE_DIR}/../ext/Zelda64Recomp/lib)
set(RECOMP_OUT ${CMAKE_SOURCE_DIR}/../recomp/RecompiledFuncs)

set(RT64_STATIC TRUE)
set(RT64_SDL_WINDOW_VULKAN TRUE)
add_compile_definitions(HLSL_CPU)
add_subdirectory(${EXT_LIB}/rt64 ${CMAKE_BINARY_DIR}/rt64)
target_include_directories(rt64 PRIVATE ${CMAKE_BINARY_DIR}/rt64/src)

add_subdirectory(${EXT_LIB}/N64ModernRuntime ${CMAKE_BINARY_DIR}/N64ModernRuntime)

# RmlUi (launcher interface), static, with FreeType from the Zelda64Recomp checkout.
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(RMLUI_SVG_PLUGIN OFF CACHE BOOL "" FORCE)
set(RMLUI_TESTS_ENABLED OFF CACHE BOOL "" FORCE)
set(RMLUI_SAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(${EXT_LIB}/RmlUi ${CMAKE_BINARY_DIR}/RmlUi)
# Recomp Achievements: talks to RecompLauncher, does nothing without it (src/achievements.cpp).
add_subdirectory(third_party/RecompAchievements/sdk ${CMAKE_BINARY_DIR}/rl_achievements)

# rdram allocation is provided by this project (TLB aliasing), see src/gauntlet_memory.cpp
target_compile_definitions(librecomp PRIVATE GAUNTLET_ALLOC)

# Recompiled game code
add_library(RecompiledFuncs STATIC)
target_compile_options(RecompiledFuncs PRIVATE -fno-strict-aliasing -Wno-unused-variable -Wno-implicit-function-declaration)
target_include_directories(RecompiledFuncs PRIVATE
    ${EXT_LIB}/N64ModernRuntime/ultramodern/include
    ${EXT_LIB}/N64ModernRuntime/librecomp/include
    ${EXT_LIB}/N64ModernRuntime/N64Recomp/include
)
file(GLOB FUNC_C_SOURCES CONFIGURE_DEPENDS ${RECOMP_OUT}/*.c)
file(GLOB FUNC_CXX_SOURCES CONFIGURE_DEPENDS ${RECOMP_OUT}/*.cpp)
target_sources(RecompiledFuncs PRIVATE ${FUNC_C_SOURCES} ${FUNC_CXX_SOURCES})

add_executable(GauntletRecompiled
    src/main.cpp
    src/gauntlet_boot.cpp
    src/gauntlet_memory.cpp
    src/gauntlet_render.cpp
    src/gauntlet_input.cpp
    src/gauntlet_bindings.cpp
    src/gauntlet_mod_api.cpp
    src/register_overlays.cpp
    src/ultra_extra.cpp
    src/crash_handler.cpp
    src/gauntlet_pak.cpp
    src/gauntlet_config.cpp
    src/launcher.cpp
    src/window_state.cpp
    src/steam_shortcut.cpp
    src/ingame_menu.cpp
    src/achievements.cpp
    src/ui/ui_renderer_rt64.cpp
    src/app.rc
    src/ui/RmlUi_Renderer_SDL.cpp
    ${EXT_LIB}/RmlUi/Backends/RmlUi_Platform_SDL.cpp
    ${CMAKE_SOURCE_DIR}/../recomp/rsp/aspMain.cpp
)
target_include_directories(GauntletRecompiled PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/ui
    ${EXT_LIB}/RmlUi/Include
    ${EXT_LIB}/RmlUi/Backends
    ${EXT_LIB}/rt64/src/contrib/nativefiledialog-extended/src/include
    ${EXT_LIB}/concurrentqueue
    ${EXT_LIB}/rt64/src
    ${EXT_LIB}/rt64/src/rhi
    ${EXT_LIB}/rt64/src/render
    ${EXT_LIB}/rt64/src/contrib
    ${EXT_LIB}/rt64/src/contrib/hlslpp/include
    ${EXT_LIB}/rt64/src/contrib/dxc/inc
    ${EXT_LIB}/rt64/src/contrib/xxHash
    ${EXT_LIB}/N64ModernRuntime/N64Recomp/include
    ${RECOMP_OUT}
    ${CMAKE_BINARY_DIR}/rt64/src
)

# Shaders of the in-game menu renderer (src/ui/ui_renderer_rt64.cpp), compiled with RT64's DXC and embedded.
set(DXC "${EXT_LIB}/rt64/src/contrib/dxc/bin/x64/dxc.exe")
set(DXC_COMMON_OPTS "-I${EXT_LIB}/rt64/src")
set(DXC_DXIL_OPTS "-Wno-ignored-attributes")
set(DXC_SPV_OPTS "-spirv" "-fspv-target-env=vulkan1.0" "-fvk-use-dx-layout")
set(DXC_PS_OPTS "${DXC_COMMON_OPTS}" "-E" "PSMain" "-T ps_6_3")
set(DXC_VS_OPTS "${DXC_COMMON_OPTS}" "-E" "VSMain" "-T vs_6_3" "-fvk-invert-y")
build_vertex_shader(GauntletRecompiled "shaders/InterfaceVS.hlsl" "shaders/InterfaceVS.hlsl")
build_pixel_shader(GauntletRecompiled "shaders/InterfacePS.hlsl" "shaders/InterfacePS.hlsl")
target_include_directories(GauntletRecompiled PRIVATE ${CMAKE_BINARY_DIR}/shaders)

include(FetchContent)
if (WIN32)
    set(SDL2_VERSION "2.30.3")
    FetchContent_Declare(sdl2
        URL https://github.com/libsdl-org/SDL/releases/download/release-${SDL2_VERSION}/SDL2-devel-${SDL2_VERSION}-VC.zip)
    FetchContent_MakeAvailable(sdl2)
    target_include_directories(GauntletRecompiled PRIVATE ${sdl2_SOURCE_DIR}/include)
    target_link_directories(GauntletRecompiled PRIVATE ${sdl2_SOURCE_DIR}/lib/x64)
    add_custom_command(TARGET GauntletRecompiled POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${sdl2_SOURCE_DIR}/lib/x64/SDL2.dll"
            "${EXT_LIB}/rt64/src/contrib/dxc/bin/x64/dxil.dll"
            "${EXT_LIB}/rt64/src/contrib/dxc/bin/x64/dxcompiler.dll"
            $<TARGET_FILE_DIR:GauntletRecompiled>)
    # Console window for now: boot debugging prints to stdout.
    target_link_libraries(GauntletRecompiled PRIVATE SDL2 Winmm.lib)
endif()

target_link_libraries(GauntletRecompiled PRIVATE
    RecompiledFuncs
    librecomp
    ultramodern
    rt64
    RmlUi::Core
    nfd
    rl_achievements
    "${EXT_LIB}/freetype-windows-binaries/release static/vs2015-2022/win64/freetype.lib"
)

# Launcher assets (markup, style, art, fonts) are copied next to the executable on every build, so that a change in
# them alone is picked up too.
add_custom_target(launcher_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets")

# The recompiled RSP microcode uses SSSE3/SSE4.1 vector intrinsics.
set_source_files_properties(${CMAKE_SOURCE_DIR}/../recomp/rsp/aspMain.cpp PROPERTIES COMPILE_OPTIONS "-march=nehalem")

# A windowed program: no console window opens with it. main() stays the entry point; logs go to the terminal it
# was started from, to redirected output, or to log.txt in the app folder (see setup_log in main.cpp).
target_link_options(GauntletRecompiled PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup
    /PDBALTPATH:%_PDB%)  # no local folder names in the released executable
