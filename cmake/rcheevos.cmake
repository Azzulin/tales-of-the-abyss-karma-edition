# rcheevos (MIT, pinned in cmake/deps.cmake): RetroAchievements' own library, for the game (src/achievements.cpp) and, its part that
# speaks with the site only, for the launcher's sign-in (launcher/ra_account.cpp). docs/fork/retroachievements.md
include(FetchContent)
FetchContent_MakeAvailable(rcheevos) # no CMakeLists.txt in the archive: only unpacked
set(toa_rc "${rcheevos_SOURCE_DIR}/src")
file(GLOB toa_rc_api "${toa_rc}/rapi/*.c")
file(GLOB toa_rc_core "${toa_rc}/rcheevos/*.c")
list(FILTER toa_rc_core EXCLUDE REGEX "rc_validate\\.c$")
list(APPEND toa_rc_api "${toa_rc}/rc_compat.c" "${toa_rc}/rc_util.c" "${toa_rc}/rc_version.c" "${toa_rc}/rhash/md5.c")
add_library(toa_rcheevos STATIC EXCLUDE_FROM_ALL ${toa_rc_api} ${toa_rc_core} "${toa_rc}/rc_client.c")
add_library(toa_rcheevos_api STATIC EXCLUDE_FROM_ALL ${toa_rc_api} "${toa_rc}/rcheevos/consoleinfo.c")
set_target_properties(toa_rcheevos_api PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreaded) # as the launcher
foreach(target IN ITEMS toa_rcheevos toa_rcheevos_api)
    target_include_directories(${target} PUBLIC "${rcheevos_SOURCE_DIR}/include" "${toa_rc}")
    target_compile_definitions(${target} PUBLIC RC_DISABLE_LUA)
    set_target_properties(${target} PROPERTIES UNITY_BUILD OFF)
    target_compile_options(${target} PRIVATE /W0)
endforeach()
