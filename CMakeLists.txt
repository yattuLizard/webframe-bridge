cmake_minimum_required(VERSION 3.24)

if(POLICY CMP0144)
    cmake_policy(SET CMP0144 NEW)
endif()

project(WebFrameBridge
    VERSION 1.2.2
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
option(FRAMEBRIDGE_WITH_SYPHON "Build with Syphon output integration on macOS" OFF)
option(FRAMEBRIDGE_BUILD_TESTS "Build Qt Test based unit tests" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

find_package(Qt6 6.5 QUIET COMPONENTS Core Gui Widgets Multimedia Network OpenGL OpenGLWidgets)
if(NOT Qt6_FOUND)
    message(FATAL_ERROR
        "Qt 6.5 or newer with Core, Gui, Widgets, Multimedia, Network, OpenGL, and OpenGLWidgets is required. "
        "Install Qt 6 and set CMAKE_PREFIX_PATH to the Qt installation, for example "
        "-DCMAKE_PREFIX_PATH=C:/Qt/6.7.3/msvc2019_64.")
endif()

if(FRAMEBRIDGE_BUILD_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
endif()

if(FRAMEBRIDGE_WITH_NDI)
    find_package(NDI REQUIRED)
endif()

if(FRAMEBRIDGE_WITH_SPOUT2)
    if(WIN32)
        find_package(Spout2 MODULE REQUIRED)
    else()
        message(WARNING "Spout2 is only supported on Windows. Building with UnsupportedSpoutOutput.")
        set(FRAMEBRIDGE_WITH_SPOUT2 OFF CACHE BOOL "Build with Spout2 SDK output integration on Windows" FORCE)
    endif()
endif()

if(FRAMEBRIDGE_WITH_SYPHON)
    if(APPLE)
        enable_language(OBJCXX)
        find_package(Syphon MODULE REQUIRED)
    else()
        message(WARNING "Syphon is only supported on macOS. Building without Syphon output.")
        set(FRAMEBRIDGE_WITH_SYPHON OFF CACHE BOOL "Build with Syphon output integration on macOS" FORCE)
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
    include/framebridge/NdiRuntimeDialog.h
    include/framebridge/NdiRuntimeLocator.h
    include/framebridge/OutputManager.h
    include/framebridge/OutputTypes.h
    include/framebridge/PreviewOutput.h
    include/framebridge/StubNdiOutput.h
    include/framebridge/StubSpoutOutput.h
    include/framebridge/StubSyphonOutput.h
    include/framebridge/UnsupportedSpoutOutput.h
    include/framebridge/VideoPreviewWidget.h
    include/framebridge/YoutubeResolverOptions.h
    include/framebridge/YtDlpUpdateDialog.h
    include/framebridge/YtDlpUpdater.h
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
    src/NdiRuntimeDialog.cpp
    src/NdiRuntimeLocator.cpp
    src/OutputManager.cpp
    src/OutputTypes.cpp
    src/PreviewOutput.cpp
    src/StubNdiOutput.cpp
    src/StubSpoutOutput.cpp
    src/StubSyphonOutput.cpp
    src/UnsupportedSpoutOutput.cpp
    src/VideoPreviewWidget.cpp
    src/YoutubeResolverOptions.cpp
    src/YtDlpUpdateDialog.cpp
    src/YtDlpUpdater.cpp
)

if(FRAMEBRIDGE_WITH_NDI)
    list(APPEND FRAMEBRIDGE_HEADERS include/framebridge/NdiOutput.h)
    list(APPEND FRAMEBRIDGE_SOURCES src/NdiOutput.cpp)
endif()

if(FRAMEBRIDGE_WITH_SPOUT2 AND WIN32)
    list(APPEND FRAMEBRIDGE_HEADERS include/framebridge/SpoutOutput.h)
    list(APPEND FRAMEBRIDGE_SOURCES src/SpoutOutput.cpp)
endif()

if(FRAMEBRIDGE_WITH_SYPHON AND APPLE)
    list(APPEND FRAMEBRIDGE_HEADERS include/framebridge/SyphonOutput.h)
    list(APPEND FRAMEBRIDGE_SOURCES src/SyphonOutput.mm)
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
        Qt6::Network
        Qt6::OpenGL
        Qt6::Widgets
        Qt6::OpenGLWidgets
)

target_compile_definitions(framebridge_core
    PUBLIC
        FRAMEBRIDGE_VERSION="${PROJECT_VERSION}"
)

if(WIN32)
    # GetFileVersionInfo for reading the NDI runtime version.
    target_link_libraries(framebridge_core PRIVATE version)
endif()

if(FRAMEBRIDGE_WITH_NDI)
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_NDI=1)
    target_include_directories(framebridge_core PRIVATE "${NDI_INCLUDE_DIR}")
else()
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_NDI=0)
endif()

if(FRAMEBRIDGE_WITH_SPOUT2 AND WIN32)
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_SPOUT2=1)
    target_include_directories(framebridge_core PRIVATE "${SPOUT2_INCLUDE_DIR}")
else()
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_SPOUT2=0)
endif()

if(FRAMEBRIDGE_WITH_SYPHON AND APPLE)
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_SYPHON=1)
    set_source_files_properties(src/SyphonOutput.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(framebridge_core
        PUBLIC
            Syphon::Syphon
            "-framework AppKit"
            "-framework OpenGL"
    )
    get_filename_component(FRAMEBRIDGE_SYPHON_FRAMEWORK_DIR "${SYPHON_FRAMEWORK}" DIRECTORY)
else()
    target_compile_definitions(framebridge_core PUBLIC FRAMEBRIDGE_WITH_SYPHON=0)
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

if(APPLE)
    set(FRAMEBRIDGE_BUNDLE_IDENTIFIER "io.github.yattulizard.webframebridge" CACHE STRING "CFBundleIdentifier of the macOS app bundle")
    # LSMinimumSystemVersion of the build tree bundle. The release package script
    # replaces it with the highest minimum macOS version of the bundled binaries.
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        set(FRAMEBRIDGE_MACOS_MINIMUM_VERSION "${CMAKE_OSX_DEPLOYMENT_TARGET}")
    else()
        set(FRAMEBRIDGE_MACOS_MINIMUM_VERSION "11.0")
    endif()
    set_target_properties(WebFrameBridge PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/MacOSXBundleInfo.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${FRAMEBRIDGE_BUNDLE_IDENTIFIER}"
        MACOSX_BUNDLE_BUNDLE_NAME "WebFrameBridge"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_COPYRIGHT "WebFrameBridge is licensed under the Apache License 2.0."
        # Bundled frameworks and libraries live in Contents/Frameworks.
        BUILD_RPATH "@executable_path/../Frameworks"
        INSTALL_RPATH "@executable_path/../Frameworks"
    )

    if(FRAMEBRIDGE_WITH_SYPHON)
        # Copy Syphon.framework into the bundle so that the build tree app runs
        # on its own. The release package script does the same for every other
        # runtime dependency.
        add_custom_command(TARGET WebFrameBridge POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:WebFrameBridge>/Frameworks"
            COMMAND rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:WebFrameBridge>/Frameworks/Syphon.framework"
            COMMAND ditto "${SYPHON_FRAMEWORK}" "$<TARGET_BUNDLE_CONTENT_DIR:WebFrameBridge>/Frameworks/Syphon.framework"
            COMMENT "Copying Syphon.framework into the app bundle"
            VERBATIM
        )
    endif()
endif()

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

    if(APPLE AND FRAMEBRIDGE_WITH_SYPHON)
        set_target_properties(framebridge_tests PROPERTIES
            BUILD_RPATH "${FRAMEBRIDGE_SYPHON_FRAMEWORK_DIR}"
        )
    endif()

    add_test(NAME framebridge_tests COMMAND framebridge_tests)
endif()
