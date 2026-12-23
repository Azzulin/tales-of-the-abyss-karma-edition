# The command that runs DXC (cmake/deps.cmake) on this machine. Its Linux build needs glibc 2.38; on an older system (Ubuntu 22.04,
# Debian 12) it runs on the C libraries of Ubuntu 24.04, unpacked in the build folder: nothing is installed, and nothing else uses them.
function(toa_dxc_command out)
    FetchContent_MakeAvailable(dxc) # the archive has no CMakeLists.txt: this only unpacks it
    if(CMAKE_HOST_WIN32)
        set(${out} "${dxc_SOURCE_DIR}/bin/x64/dxc.exe" PARENT_SCOPE) # the Windows release's layout
        return()
    endif()
    set(dxc "${dxc_SOURCE_DIR}/bin/dxc")
    execute_process(COMMAND "${dxc}" --version RESULT_VARIABLE failed OUTPUT_QUIET ERROR_QUIET)
    if(NOT failed)
        set(${out} "${dxc}" PARENT_SCOPE)
        return()
    endif()
    set(libs "${CMAKE_BINARY_DIR}/_deps/dxc-libs")
    set(pool "https://archive.ubuntu.com/ubuntu/pool/main")
    foreach(package IN ITEMS # Ubuntu 24.04 as it was released: these files stay on the server
            "g/glibc/libc6_2.39-0ubuntu8_amd64.deb|af36c7ac770770fe3d3c10e85d6bc538e76e57570ba7db7d397fb9f654783ef3"
            "g/gcc-14/libgcc-s1_14-20240412-0ubuntu1_amd64.deb|a39efdcaa2245f026dc3254ce14fcff255fc430a17064632b6ba7c5da974a912"
            "g/gcc-14/libstdc++6_14-20240412-0ubuntu1_amd64.deb|4863e880d6ee538e4734c430c5579c1ac933b88a42c25bc9980d0f148c54b21e"
            "z/zlib/zlib1g_1.3.dfsg-3.1ubuntu2_amd64.deb|0b93d16d7498f092fa3070fbbad28cdbc6b3d640f1a7681b96fc37f20d1219f1")
        string(REPLACE "|" ";" package "${package}")
        list(GET package 0 path)
        list(GET package 1 sha256)
        get_filename_component(file "${path}" NAME)
        if(NOT EXISTS "${libs}/${file}.done")
            file(DOWNLOAD "${pool}/${path}" "${TOA_DEPS_DIR}/${file}" EXPECTED_HASH SHA256=${sha256} TLS_VERIFY ON)
            file(ARCHIVE_EXTRACT INPUT "${TOA_DEPS_DIR}/${file}" DESTINATION "${libs}/${file}.parts")
            file(GLOB data "${libs}/${file}.parts/data.tar*")
            file(ARCHIVE_EXTRACT INPUT "${data}" DESTINATION "${libs}")
            file(REMOVE_RECURSE "${libs}/${file}.parts")
            file(TOUCH "${libs}/${file}.done")
        endif()
    endforeach()
    set(folder "${libs}/usr/lib/x86_64-linux-gnu")
    set(command "${folder}/ld-linux-x86-64.so.2" --library-path "${folder}:${dxc_SOURCE_DIR}/lib" "${dxc}")
    execute_process(COMMAND ${command} --version RESULT_VARIABLE failed OUTPUT_VARIABLE text ERROR_VARIABLE text)
    if(failed)
        message(FATAL_ERROR "The shader compiler (DXC) does not run on this system: ${text}")
    endif()
    message(STATUS "DXC runs on Ubuntu 24.04's C libraries (this system's are older than glibc 2.38)")
    set(${out} ${command} PARENT_SCOPE)
endfunction()
