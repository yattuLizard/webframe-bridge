cmake_minimum_required(VERSION 3.24)

if(POLICY CMP0144)
    cmake_policy(SET CMP0144 NEW)
endif()

project(WebFrameBridge
    VERSION 0.1.0
    DESCRIPTION "URL video player that bridges playback to NDI and Spout2 outputs"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

option(FRAMEBRIDGE_WITH_NDI "Build with NDI SDK output integration" OFF)
option(FRAMEBRIDGE_WITH_SPOUT2 "Build with Spout2 SDK output integration on Windows" OFF)
option(FRAMEBRIDGE_BUILD_TESTS "Build Qt Test based unit tests" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

find_package(Qt6 6.5 QUIET COMPONENTS Core Gui Widgets Multimedia OpenGL OpenGLWidgets)
if(NOT Qt6_FOUND)
    message(FATAL_ERROR
        "Qt 6.5 or newer with Core, Gui, Widgets, Multimedia, OpenGL, and OpenGLWidgets is required. "
        "Install Qt 6 and set CMAKE_PREFIX_PATH to the Qt installation, for example "
        "-DCMAKE_PREFIX_PATH=C:/Qt/6.7.3/msvc2019_64.")
endif()

if(FRAMEBRIDGE_BUILD_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
endif()

if(FRAMEBRIDGE_WITH_NDI)
    find_package(NDI REQUIRED)
    if(NDI_ROOT)
        file(TO_CMAKE_PATH "${NDI_ROOT}" FRAMEBRIDGE_NDI_ROOT_HINT)
    elseif(DEFINED ENV{NDI_ROOT})
        file(TO_CMAKE_PATH "$ENV{NDI_ROOT}" FRAMEBRIDGE_NDI_ROOT_HINT)
    elseif(DEFINED ENV{NDI_SDK_DIR})
        file(TO_CMAKE_PATH "$ENV{NDI_SDK_DIR}" FRAMEBRIDGE_NDI_ROOT_HINT)
    elseif(DEFINED ENV{NDI_SDK})
        file(TO_CMAKE_PATH "$ENV{NDI_SDK}" FRAMEBRIDGE_NDI_ROOT_HINT)
    endif()
endif()

if(FRAMEBRIDGE_WITH_SPOUT2)
    if(WIN32)
        find_package(Spout2 MODULE REQUIRED)
        if(SPOUT2_ROOT)
            file(TO_CMAKE_PATH "${SPOUT2_ROOT}" FRAMEBRIDGE_SPOUT2_ROOT_HINT)
        elseif(DEFINED ENV{SPOUT2_ROOT})
            file(TO_CMAKE_PATH "$ENV{SPOUT2_ROOT}" FRAMEBRIDGE_SPOUT2_ROOT_HINT)
        elseif(DEFINED ENV{SPOUT2_SDK_DIR})
            file(TO_CMAKE_PATH "$ENV{SPOUT2_SDK_DIR}" FRAMEBRIDGE_SPOUT2_ROOT_HINT)
        elseif(DEFINED ENV{SPOUT2_SDK})
            file(TO_CMAKE_PATH "$ENV{SPOUT2_SDK}" FRAMEBRIDGE_SPOUT2_ROOT_HINT)
        endif()
    else()
        message(WARNING "Spout2 is only supported on Windows. Building with UnsupportedSpoutOutput.")
        set(FRAMEBRIDGE_WITH_SPOUT2 OFF CACHE BOOL "Build with Spout2 SDK output integration on Windows" FORCE)
    endif()
endif()

set(FRAMEBRIDGE_HEADERS
    include/framebridge/AudioVideoSynchronizer.h
    include/framebridge/AppOptions.h
    include/framebridge/CommandLineOptions.h
    include/framebridge/ConfigStore.h
    include/framebridge/FfmpegAudioCapture.h
    include/framebridge/FfmpegPlaybackController.h
    include/framebridge/FfmpegThumbnailer.h
    include/framebridge/FfmpegVideoCapture.h
    include/framebridge/IOutputSink.h
    include/framebridge/LocalAudioOutput.h
    include/framebridge/LicenseDialog.h
    include/framebridge/Logger.h
    include/framebridge/MainWindow.h
    include/framebridge/MpvPlayer.h
    include/framebridge/MpvRenderWidget.h
    include/framebridge/OutputManager.h
    include/framebridge/OutputTypes.h
    include/framebridge/PreviewOutput.h
    include/framebridge/StubNdiOutput.h
    include/framebridge/StubSpoutOutput.h
    include/framebridge/UnsupportedSpoutOutput.h
    include/framebridge/VideoPreviewWidget.h
    include/framebridge/YoutubeResolverOptions.h
)

set(FRAMEBRIDGE_SOURCES
    src/AudioVideoSynchronizer.cpp
    src/AppOptions.cpp
    src/CommandLineOptions.cpp
    src/ConfigStore.cpp
    src/FfmpegAudioCapture.cpp
    src/FfmpegPlaybackController.cpp
    src/FfmpegThumbnailer.cpp
    src/FfmpegVideoCapture.cpp
    src/LocalAudioOutput.cpp
    src/LicenseDialog.cpp
    src/Logger.cpp
    src/MainWindow.cpp
    src/MpvPlayer.cpp
    src/MpvRenderWidget.cpp
    src/OutputManager.cpp
    src/OutputTypes.cpp
    src/PreviewOutput.cpp
    src/StubNdiOutput.cpp
    src/StubSpoutOutput.cpp
    src/UnsupportedSpoutOutput.cpp
    src/VideoPreviewWidget.cpp
    src/YoutubeResolverOptions.cpp
)

if(FRAMEBRIDGE_WITH_NDI)
    list(APPEND FRAMEBRIDGE_HEADERS include/framebridge/NdiOutput.h)
    list(APPEND FRAMEBRIDGE_SOURCES src/NdiOutput.cpp)
endif()

if(FRAMEBRIDGE_WITH_SPOUT2 AND WIN32)
    list(APPEND FRAMEBRIDGE_HEADERS include/framebridge/SpoutOutput.h)
    list(APPEND FRAMEBRIDGE_SOURCES src/SpoutOutput.cpp)
endif()

add_library(framebridge_core STATIC
    ${FRAMEBRIDGE_HEADERS}
    ${FRAMEBRIDGE_SOURCES}
    resources/framebridge_resources.qrc
)

target_include_directories(framebridge_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(framebridge_core
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Multimedia
        Qt6::OpenGL
        Qt6::Widgets
        Qt6::OpenGLWidgets
)

target_compile_definitions(framebridge_core
    PUBLIC
        FRAMEBRIDGE_VERSION="${PROJECT_VERSION}"
)

if(FRAMEBRIDGE_WITH_NDI)
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_NDI=1)
    target_include_directories(framebridge_core PRIVATE "${NDI_INCLUDE_DIR}")
    if(FRAMEBRIDGE_NDI_ROOT_HINT)
        target_compile_definitions(framebridge_core PRIVATE FRAMEBRIDGE_NDI_ROOT_HINT="${FRAMEBRIDGE_NDI_ROOT_HINT}")
    endif()
else()
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_NDI=0)
endif()

if(FRAMEBRIDGE_WITH_SPOUT2 AND WIN32)
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_SPOUT2=1)
    target_include_directories(framebridge_core PRIVATE "${SPOUT2_INCLUDE_DIR}")
    if(FRAMEBRIDGE_SPOUT2_ROOT_HINT)
        target_compile_definitions(framebridge_core PRIVATE FRAMEBRIDGE_SPOUT2_ROOT_HINT="${FRAMEBRIDGE_SPOUT2_ROOT_HINT}")
    endif()
else()
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_SPOUT2=0)
endif()

add_executable(WebFrameBridge
    src/main.cpp
)

target_link_libraries(WebFrameBridge
    PRIVATE
        framebridge_core
)

set_target_properties(WebFrameBridge PROPERTIES
    OUTPUT_NAME "WebFrameBridge"
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

if(FRAMEBRIDGE_BUILD_TESTS)
    enable_testing()

    add_executable(framebridge_tests
        tests/tst_project.cpp
    )

    target_link_libraries(framebridge_tests
        PRIVATE
            framebridge_core
            Qt6::Test
    )

    target_compile_definitions(framebridge_tests
        PRIVATE
            FRAMEBRIDGE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )

    add_test(NAME framebridge_tests COMMAND framebridge_tests)
endif()
