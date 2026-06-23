set(SPOUT2_ROOT "" CACHE PATH "Root directory of the Spout2 SDK")

find_path(SPOUT2_INCLUDE_DIR
    NAMES SpoutLibrary.h Spout.h
    HINTS
        "${SPOUT2_ROOT}/include"
        "${SPOUT2_ROOT}/include/SpoutGL"
        "${SPOUT2_ROOT}/include/SpoutLibrary"
        "${SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/include"
        "${SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/include/SpoutGL"
        "${SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/include/SpoutLibrary"
        "$ENV{SPOUT2_ROOT}/include"
        "$ENV{SPOUT2_ROOT}/include/SpoutGL"
        "$ENV{SPOUT2_ROOT}/include/SpoutLibrary"
        "$ENV{SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/include"
        "$ENV{SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/include/SpoutGL"
        "$ENV{SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/include/SpoutLibrary"
        "$ENV{SPOUT2_SDK_DIR}/include"
        "$ENV{SPOUT2_SDK_DIR}/include/SpoutGL"
        "$ENV{SPOUT2_SDK_DIR}/include/SpoutLibrary"
        "$ENV{SPOUT2_SDK}/include"
        "$ENV{SPOUT2_SDK}/include/SpoutGL"
        "$ENV{SPOUT2_SDK}/include/SpoutLibrary"
)

find_library(SPOUT2_LIBRARY
    NAMES SpoutLibrary Spout Spout2
    HINTS
        "${SPOUT2_ROOT}/lib"
        "${SPOUT2_ROOT}/lib/x64"
        "${SPOUT2_ROOT}/MD/lib"
        "${SPOUT2_ROOT}/MT/lib"
        "${SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/MD/lib"
        "${SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/MT/lib"
        "$ENV{SPOUT2_ROOT}/lib"
        "$ENV{SPOUT2_ROOT}/lib/x64"
        "$ENV{SPOUT2_ROOT}/MD/lib"
        "$ENV{SPOUT2_ROOT}/MT/lib"
        "$ENV{SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/MD/lib"
        "$ENV{SPOUT2_ROOT}/sdk/Spout-SDK-binaries/Libs_2-007-017/MT/lib"
        "$ENV{SPOUT2_SDK_DIR}/lib"
        "$ENV{SPOUT2_SDK_DIR}/lib/x64"
        "$ENV{SPOUT2_SDK_DIR}/MD/lib"
        "$ENV{SPOUT2_SDK_DIR}/MT/lib"
        "$ENV{SPOUT2_SDK}/lib"
        "$ENV{SPOUT2_SDK}/lib/x64"
        "$ENV{SPOUT2_SDK}/MD/lib"
        "$ENV{SPOUT2_SDK}/MT/lib"
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(Spout2
    REQUIRED_VARS SPOUT2_INCLUDE_DIR SPOUT2_LIBRARY
)

if(Spout2_FOUND AND NOT TARGET Spout2::Spout2)
    add_library(Spout2::Spout2 UNKNOWN IMPORTED)
    set_target_properties(Spout2::Spout2 PROPERTIES
        IMPORTED_LOCATION "${SPOUT2_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${SPOUT2_INCLUDE_DIR}"
    )
endif()

mark_as_advanced(SPOUT2_INCLUDE_DIR SPOUT2_LIBRARY)
