set(NDI_ROOT "" CACHE PATH "Root directory of the NDI SDK")

find_path(NDI_INCLUDE_DIR
    NAMES Processing.NDI.Lib.h
    HINTS
        "${NDI_ROOT}/Include"
        "${NDI_ROOT}/include"
        "$ENV{NDI_ROOT}/Include"
        "$ENV{NDI_ROOT}/include"
        "$ENV{NDI_SDK_DIR}/Include"
        "$ENV{NDI_SDK_DIR}/include"
        "$ENV{NDI_SDK}/Include"
        "$ENV{NDI_SDK}/include"
)

find_library(NDI_LIBRARY
    NAMES Processing.NDI.Lib.x64 Processing.NDI.Lib.x86_64 NDIlib ndi
    HINTS
        "${NDI_ROOT}/lib"
        "${NDI_ROOT}/lib/x64"
        "${NDI_ROOT}/Lib"
        "${NDI_ROOT}/Lib/x64"
        "${NDI_ROOT}/lib/x86_64-linux-gnu"
        "${NDI_ROOT}/lib/aarch64-linux-gnu"
        "${NDI_ROOT}/lib/arm64"
        "$ENV{NDI_ROOT}/lib"
        "$ENV{NDI_ROOT}/lib/x64"
        "$ENV{NDI_ROOT}/Lib"
        "$ENV{NDI_ROOT}/Lib/x64"
        "$ENV{NDI_ROOT}/lib/x86_64-linux-gnu"
        "$ENV{NDI_ROOT}/lib/aarch64-linux-gnu"
        "$ENV{NDI_ROOT}/lib/arm64"
        "$ENV{NDI_SDK_DIR}/lib"
        "$ENV{NDI_SDK_DIR}/lib/x64"
        "$ENV{NDI_SDK_DIR}/Lib"
        "$ENV{NDI_SDK_DIR}/Lib/x64"
        "$ENV{NDI_SDK_DIR}/lib/x86_64-linux-gnu"
        "$ENV{NDI_SDK_DIR}/lib/aarch64-linux-gnu"
        "$ENV{NDI_SDK_DIR}/lib/arm64"
        "$ENV{NDI_SDK}/lib"
        "$ENV{NDI_SDK}/lib/x64"
        "$ENV{NDI_SDK}/Lib"
        "$ENV{NDI_SDK}/Lib/x64"
        "$ENV{NDI_SDK}/lib/x86_64-linux-gnu"
        "$ENV{NDI_SDK}/lib/aarch64-linux-gnu"
        "$ENV{NDI_SDK}/lib/arm64"
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(NDI
    REQUIRED_VARS NDI_INCLUDE_DIR NDI_LIBRARY
)

if(NDI_FOUND AND NOT TARGET NDI::NDI)
    add_library(NDI::NDI UNKNOWN IMPORTED)
    set_target_properties(NDI::NDI PROPERTIES
        IMPORTED_LOCATION "${NDI_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${NDI_INCLUDE_DIR}"
    )
endif()

mark_as_advanced(NDI_INCLUDE_DIR NDI_LIBRARY)
