set(NDI_ROOT "" CACHE PATH "Root directory of the NDI SDK")

# WebFrameBridge loads the NDI runtime at run time (see NdiRuntimeLocator), so
# only the SDK headers are required to build. The runtime library is looked up
# as well so that packaging scripts and other targets can use NDI_LIBRARY when
# it is available, but its absence does not fail the build.

set(_ndi_roots
    "${NDI_ROOT}"
    "$ENV{NDI_ROOT}"
    "$ENV{NDI_SDK_DIR}"
    "$ENV{NDI_SDK}"
)
if(APPLE)
    # Default location of the "NDI SDK for Apple" installer.
    list(APPEND _ndi_roots "/Library/NDI SDK for Apple")
endif()

set(_ndi_include_hints "")
set(_ndi_library_hints "")
foreach(_ndi_root IN LISTS _ndi_roots)
    if(_ndi_root STREQUAL "")
        continue()
    endif()
    list(APPEND _ndi_include_hints
        "${_ndi_root}/Include"
        "${_ndi_root}/include"
    )
    list(APPEND _ndi_library_hints
        "${_ndi_root}/lib"
        "${_ndi_root}/lib/x64"
        "${_ndi_root}/Lib"
        "${_ndi_root}/Lib/x64"
        "${_ndi_root}/lib/x86_64-linux-gnu"
        "${_ndi_root}/lib/aarch64-linux-gnu"
        "${_ndi_root}/lib/arm64"
        # NDI SDK for Apple keeps the macOS runtime in lib/macOS.
        "${_ndi_root}/lib/macOS"
    )
endforeach()

find_path(NDI_INCLUDE_DIR
    NAMES Processing.NDI.Lib.h
    HINTS ${_ndi_include_hints}
)

find_library(NDI_LIBRARY
    NAMES Processing.NDI.Lib.x64 Processing.NDI.Lib.x86_64 NDIlib ndi
    HINTS ${_ndi_library_hints}
)

unset(_ndi_roots)
unset(_ndi_root)
unset(_ndi_include_hints)
unset(_ndi_library_hints)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(NDI
    REQUIRED_VARS NDI_INCLUDE_DIR
)

if(NDI_FOUND AND NOT TARGET NDI::NDI)
    if(NDI_LIBRARY)
        add_library(NDI::NDI UNKNOWN IMPORTED)
        set_target_properties(NDI::NDI PROPERTIES
            IMPORTED_LOCATION "${NDI_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${NDI_INCLUDE_DIR}"
        )
    else()
        add_library(NDI::NDI INTERFACE IMPORTED)
        set_target_properties(NDI::NDI PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${NDI_INCLUDE_DIR}"
        )
    endif()
endif()

mark_as_advanced(NDI_INCLUDE_DIR NDI_LIBRARY)
