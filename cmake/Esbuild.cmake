# esbuild compiles TypeScript in the asset cooker. It is a build tool only: nothing of it ships with a game. Building it
# from source needs Go, so this downloads the official binary from the npm registry, pinned by checksum.
# To use another copy (for example offline), configure with -DGE_ESBUILD=/path/to/esbuild.
set(GE_ESBUILD_VERSION "0.28.2")

if(NOT GE_ESBUILD)
    if(CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "arm64")
        set(_esbuild_package "darwin-arm64")
        set(_esbuild_sha512 "9f82aa90e42badac4725c82333546fc1b8a07d028828956933bc69f8ab318b2512ad17485e7b7bdd586b3c0c747d5e388607e62152a3c4c37d275b798f249593")
    else()
        set(_esbuild_package "darwin-x64")
        set(_esbuild_sha512 "baaeacb885983f7eeacc675d04a3f0e501103e2e8788b1ac3bb5269297f2698350dc3fab37ac3a59fc07fa7baa7065d6bdac06c31384ae83b86069c587de5acf")
    endif()

    # Shared by all presets.
    set(_esbuild_dir "${CMAKE_SOURCE_DIR}/build/tools/esbuild-${GE_ESBUILD_VERSION}")
    set(_esbuild_binary "${_esbuild_dir}/package/bin/esbuild")
    if(NOT EXISTS "${_esbuild_binary}")
        set(_esbuild_archive "${_esbuild_dir}/${_esbuild_package}.tgz")
        message(STATUS "Downloading esbuild ${GE_ESBUILD_VERSION}")
        file(DOWNLOAD
            "https://registry.npmjs.org/@esbuild/${_esbuild_package}/-/${_esbuild_package}-${GE_ESBUILD_VERSION}.tgz"
            "${_esbuild_archive}" STATUS _esbuild_status TLS_VERIFY ON)
        list(GET _esbuild_status 0 _esbuild_code)
        if(NOT _esbuild_code EQUAL 0)
            file(REMOVE "${_esbuild_archive}")
            message(FATAL_ERROR "Cannot download esbuild: ${_esbuild_status}. Set GE_ESBUILD to a local copy.")
        endif()
        file(SHA512 "${_esbuild_archive}" _esbuild_actual)
        if(NOT _esbuild_actual STREQUAL _esbuild_sha512)
            file(REMOVE "${_esbuild_archive}")
            message(FATAL_ERROR "The esbuild download has the wrong checksum: ${_esbuild_actual}")
        endif()
        file(ARCHIVE_EXTRACT INPUT "${_esbuild_archive}" DESTINATION "${_esbuild_dir}")
        file(REMOVE "${_esbuild_archive}")
    endif()
    set(GE_ESBUILD "${_esbuild_binary}")
endif()
message(STATUS "esbuild: ${GE_ESBUILD}")
