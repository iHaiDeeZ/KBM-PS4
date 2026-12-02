# KBM-PS4 app (KBMP00001): starts the keyboard-and-mouse converter, edits its settings, tests keys.
# CPU-drawn screen (src/gfx.cpp), no GPU stack.
#   app/build.sh
cmake_minimum_required(VERSION 3.20)
project(kbm_app C CXX ASM)
include($ENV{PS4_KIT}/ps4-kit.cmake)

set(KBM_APP_VERSION "00.10" CACHE STRING "Version shown on screen")

add_executable(kbm_app src/ps4_main.cpp src/app.cpp src/gfx.cpp)
target_compile_features(kbm_app PRIVATE cxx_std_20)
target_compile_definitions(kbm_app PRIVATE KBM_APP_VERSION="${KBM_APP_VERSION}")
target_compile_options(kbm_app PRIVATE -O2 -Wno-unused-function)
target_link_libraries(kbm_app PRIVATE -lSceUserService -lScePad -lSceVideoOut -lSceSystemService)
# ps4-kit wraps statvfs / fstatvfs; with nothing here calling them the C library's member is never
# loaded and create-fself refuses the eboot ("missing module for symbol (fstatvfs)"): load it.
target_link_options(kbm_app PRIVATE --undefined=statvfs --undefined=fstatvfs)
ps4_kit_app(kbm_app)
