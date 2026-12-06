set(SYPHON_ROOT "" CACHE PATH "Directory that contains Syphon.framework (see scripts/fetch-syphon-macos.sh)")

# Syphon.framework is built from source by scripts/fetch-syphon-macos.sh into
# .deps/syphon. It is BSD-licensed, linked dynamically, and copied into the app
# bundle's Contents/Frameworks.
find_library(SYPHON_FRAMEWORK
    NAMES Syphon
    HINTS
        "${SYPHON_ROOT}"
        "$ENV{SYPHON_ROOT}"
        "${CMAKE_SOURCE_DIR}/.deps/syphon"
    NO_DEFAULT_PATH
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(Syphon
    REQUIRED_VARS SYPHON_FRAMEWORK
)

if(Syphon_FOUND AND NOT TARGET Syphon::Syphon)
    add_library(Syphon::Syphon INTERFACE IMPORTED)
    set_target_properties(Syphon::Syphon PROPERTIES
        INTERFACE_LINK_LIBRARIES "${SYPHON_FRAMEWORK}"
    )
endif()

mark_as_advanced(SYPHON_FRAMEWORK)
