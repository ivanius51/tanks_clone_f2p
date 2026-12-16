#/****************************************************************************
# Copyright (c) 2013-2014 cocos2d-x.org
# Copyright (c) 2015-2017 Chukong Technologies Inc.
#
# http://www.cocos2d-x.org
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:

# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.

# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
# ****************************************************************************/

cmake_minimum_required(VERSION 3.21)

set(APP_NAME TanksClone)

project(${APP_NAME})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(TANKS_ENABLE_DEBUG_TOOLS "Enable test mode and F3 debugging tools" OFF)

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND MSVC)
    add_compile_definitions(
        _HAS_AUTO_PTR_ETC=1
        RAPIDJSON_HAS_CXX11_RVALUE_REFS=1
    )
endif()

set(COCOS2DX_ROOT_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cocos2d)
set(CMAKE_MODULE_PATH ${COCOS2DX_ROOT_PATH}/cmake/Modules/)

include(CocosBuildSet)

# CocosBuildSet resets the standard to C++11.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The engine is built once by tools/engine_libs.ps1 into libs/<Debug|Release>; the game only links those binaries.
option(TANKS_PREBUILT_ENGINE "Link the prebuilt engine from libs/ instead of building it" ON)
if(TANKS_PREBUILT_ENGINE)
    include(cmake/PrebuiltEngine.cmake)
else()
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)
endif()

# record sources, headers, resources...
set(GAME_SOURCE)
set(GAME_HEADER)

set(GAME_RES_FOLDER
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
    )
if(APPLE OR WINDOWS)
    cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
endif()

include_directories(
        Classes
        ${COCOS2DX_ROOT_PATH}/cocos/audio/include/
)
# add cross-platforms source files and header files 
option(TANKS_LIFE_LOG "log the creation and destruction of objects, widgets and scenes (life +/-)" OFF)
if(TANKS_LIFE_LOG)
    add_compile_definitions(TANKS_LIFE_LOG)
endif()

file(GLOB_RECURSE GAME_CLASSES_SOURCE CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Classes/*.cpp")
file(GLOB_RECURSE GAME_CLASSES_HEADER CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Classes/*.h")
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/Classes" PREFIX "Classes"
             FILES ${GAME_CLASSES_SOURCE} ${GAME_CLASSES_HEADER})
list(APPEND GAME_SOURCE ${GAME_CLASSES_SOURCE})
list(APPEND GAME_HEADER ${GAME_CLASSES_HEADER})

if(ANDROID)
    # change APP_NAME to the share library name for Android, it's value depend on AndroidManifest.xml
    set(APP_NAME MyGame)
    list(APPEND GAME_SOURCE
         proj.android/app/jni/hellocpp/main.cpp
         )
elseif(LINUX)
    list(APPEND GAME_SOURCE
         proj.linux/main.cpp
         )
elseif(WINDOWS)
    list(APPEND GAME_HEADER
         proj.win32/main.h
         proj.win32/resource.h
         )
    list(APPEND GAME_SOURCE
         proj.win32/main.cpp
         proj.win32/game.rc
         ${common_res_files}
         )
elseif(APPLE)
    if(IOS)
        list(APPEND GAME_HEADER
             proj.ios_mac/ios/AppController.h
             proj.ios_mac/ios/RootViewController.h
             )
        set(APP_UI_RES
            proj.ios_mac/ios/LaunchScreen.storyboard
            proj.ios_mac/ios/LaunchScreenBackground.png
            proj.ios_mac/ios/Images.xcassets
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/ios/main.m
             proj.ios_mac/ios/AppController.mm
             proj.ios_mac/ios/RootViewController.mm
             proj.ios_mac/ios/Prefix.pch
             ${APP_UI_RES}
             )
    elseif(MACOSX)
        set(APP_UI_RES
            proj.ios_mac/mac/Icon.icns
            proj.ios_mac/mac/Info.plist
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/mac/main.cpp
             proj.ios_mac/mac/Prefix.pch
             ${APP_UI_RES}
             )
    endif()
    list(APPEND GAME_SOURCE ${common_res_files})
endif()

# mark app complie info and libs info
set(APP_SRC
    ${GAME_SOURCE}
    ${GAME_HEADER}
    )
if(NOT ANDROID)
    add_executable(${APP_NAME} ${APP_SRC})
else()
    add_library(${APP_NAME} SHARED ${APP_SRC})
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos/platform/android ${ENGINE_BINARY_PATH}/cocos/platform)
    target_link_libraries(${APP_NAME} -Wl,--whole-archive cpp_android_spec -Wl,--no-whole-archive)
endif()
target_link_libraries(${APP_NAME} cocos2d)

setup_cocos_app_config(${APP_NAME})
set(APP_RES_DIR "$<TARGET_FILE_DIR:${APP_NAME}>/Resources")
target_compile_features(${APP_NAME} PRIVATE cxx_std_20)

# Same precompiled header as the MSBuild project; the files marked NotUsing in TanksClone.vcxproj skip it here too.
if(MSVC)
    target_precompile_headers(${APP_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Classes/Pch.h")
    set(TANKS_NO_PCH_SOURCES ${GAME_CLASSES_SOURCE})
    list(FILTER TANKS_NO_PCH_SOURCES INCLUDE REGEX "/Classes/viewmodel/(EditorStyle|HudLayout|MenuDef|MenuEditSession|MenuLayout|SplashStyle|ViewDef|WidgetDef|WidgetEditSession|WidgetStyle)\\.cpp$")
    set_source_files_properties(${TANKS_NO_PCH_SOURCES} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

if (WIN32)
    if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${APP_NAME} PRIVATE /Oy-)
    endif()
    target_compile_definitions(${APP_NAME} PRIVATE
        _WIN32
        _WINDOWS
        CC_TARGET_PLATFORM=CC_PLATFORM_WIN32
        NOMINMAX
    )
endif()

if(WINDOWS)
    target_compile_definitions(${APP_NAME} PRIVATE UNICODE _UNICODE)
endif()

# Gamepads through SDL (joystick + gamecontroller only, no SDL window): Windows now; Linux and Android use their own SDL build later.
# The import library and DLL are not in the repo (third_party/SDL2/lib/x86, see docs/DESIGN_NOTES.md): without them the build keeps XInput.
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL2/lib/x86/SDL2.lib)
    set(TANKS_SDL_DEFAULT ON)
else()
    set(TANKS_SDL_DEFAULT OFF)
endif()
option(TANKS_SDL_INPUT "Read gamepads through SDL2 instead of XInput" ${TANKS_SDL_DEFAULT})
if(WINDOWS AND TANKS_SDL_INPUT)
    set(TANKS_SDL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL2)
    target_compile_definitions(${APP_NAME} PRIVATE TANKS_SDL_INPUT=1)
    target_include_directories(${APP_NAME} PRIVATE ${TANKS_SDL_DIR}/include)
    target_link_libraries(${APP_NAME} ${TANKS_SDL_DIR}/lib/x86/SDL2.lib)
    add_custom_command(TARGET ${APP_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${TANKS_SDL_DIR}/lib/x86/SDL2.dll $<TARGET_FILE_DIR:${APP_NAME}>)
endif()

if(TANKS_ENABLE_DEBUG_TOOLS)
    target_compile_definitions(${APP_NAME} PRIVATE TANKS_DEBUG_TOOLS)
endif()

# Dear ImGui (MIT, third_party/imgui) for the editor panels: debug tools on Windows only (the MSBuild .sln does not compile it).
if(TANKS_ENABLE_DEBUG_TOOLS AND WINDOWS)
    set(TANKS_IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)
    set(TANKS_IMGUI_SOURCE
        ${TANKS_IMGUI_DIR}/imgui.cpp
        ${TANKS_IMGUI_DIR}/imgui_draw.cpp
        ${TANKS_IMGUI_DIR}/imgui_tables.cpp
        ${TANKS_IMGUI_DIR}/imgui_widgets.cpp
        ${TANKS_IMGUI_DIR}/backends/imgui_impl_opengl3.cpp)
    target_sources(${APP_NAME} PRIVATE ${TANKS_IMGUI_SOURCE})
    set_source_files_properties(${TANKS_IMGUI_SOURCE} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_include_directories(${APP_NAME} PRIVATE ${TANKS_IMGUI_DIR})
    target_compile_definitions(${APP_NAME} PRIVATE TANKS_IMGUI)
endif()

if(APPLE)
    set_target_properties(${APP_NAME} PROPERTIES RESOURCE "${APP_UI_RES}")
    if(MACOSX)
        set_target_properties(${APP_NAME} PROPERTIES
                              MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/mac/Info.plist"
                              )
    elseif(IOS)
        cocos_pak_xcode(${APP_NAME} INFO_PLIST "iOSBundleInfo.plist.in")
        set_xcode_property(${APP_NAME} ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon")
    endif()
elseif(WINDOWS)
    if(TANKS_PREBUILT_ENGINE)
        add_custom_command(TARGET ${APP_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${TANKS_LIBS_ROOT}/$<IF:$<CONFIG:Debug>,Debug,Release>" "$<TARGET_FILE_DIR:${APP_NAME}>")
    else()
        cocos_copy_target_dll(${APP_NAME})
    endif()
endif()

if(LINUX OR WINDOWS)
    # One process syncs the whole folder; cocos_copy_target_res starts two cmake.exe per file (~45 s per link on Windows).
    if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.26)
        add_custom_command(TARGET ${APP_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${GAME_RES_FOLDER} ${APP_RES_DIR})
    else()
        cocos_copy_target_res(${APP_NAME} COPY_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
    endif()
endif()
