# Tales of the Abyss.app: the launcher for macOS (host.mm), the same page (../ui) and commands as toa_launcher.exe.
# The bundle goes next to toa (the data root is the folder that holds the .app). Ad-hoc signed: it runs on this Mac;
# a copy downloaded from elsewhere is quarantined and needs a right click, Open.
set(TOA_LAUNCHER_ICNS "${CMAKE_SOURCE_DIR}/resources/toa.icns" CACHE FILEPATH "Icon (.icns) for Tales of the Abyss.app")

add_executable(toa_launcher_mac MACOSX_BUNDLE
    host.mm util_posix.cpp ../config.cpp ../disc.cpp ../release.cpp ../memcard.cpp ../saves.cpp)
# disc.cpp names the USA release through TOA_S (src/region/region.h); the Japanese one is in release.cpp (src/region/region_jp.h).
target_compile_options(toa_launcher_mac PRIVATE "$<$<COMPILE_LANGUAGE:CXX,OBJCXX>:-include${CMAKE_SOURCE_DIR}/src/region/region.h>")
target_include_directories(toa_launcher_mac PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/.." "${CMAKE_SOURCE_DIR}/src")
target_compile_options(toa_launcher_mac PRIVATE -Wall -Wextra $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
target_link_libraries(toa_launcher_mac PRIVATE "-framework Cocoa" "-framework WebKit" "-framework CoreFoundation" "-framework UniformTypeIdentifiers")
set_target_properties(toa_launcher_mac PROPERTIES
    OUTPUT_NAME "Tales of the Abyss"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    MACOSX_BUNDLE_BUNDLE_NAME "Tales of the Abyss"
    MACOSX_BUNDLE_GUI_IDENTIFIER "local.toa.launcher"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${CMAKE_PROJECT_VERSION}" # project() in the top CMakeLists.txt
    MACOSX_BUNDLE_BUNDLE_VERSION "${CMAKE_PROJECT_VERSION}")
target_compile_definitions(toa_launcher_mac PRIVATE "TOA_VERSION=\"${CMAKE_PROJECT_VERSION}\"")
if(EXISTS "${TOA_LAUNCHER_ICNS}") # the same mark as resources/toa.ico, written by tools/make_toa_icns.py
    set(toa_launcher_icns "${TOA_LAUNCHER_ICNS}")
else() # fallback: the launcher's own disc mark, written by icon/make_icon.py (clean PNG entries; iconutil would add sRGB + eXIf)
    set(toa_launcher_icns "${CMAKE_CURRENT_SOURCE_DIR}/icon/AppIcon.icns")
endif()
get_filename_component(toa_launcher_icns_name "${toa_launcher_icns}" NAME)
target_sources(toa_launcher_mac PRIVATE "${toa_launcher_icns}")
set_source_files_properties("${toa_launcher_icns}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set_target_properties(toa_launcher_mac PROPERTIES MACOSX_BUNDLE_ICON_FILE "${toa_launcher_icns_name}")

set_property(TARGET toa_launcher_mac APPEND PROPERTY LINK_DEPENDS ${TOA_LAUNCHER_UI_FILES})
add_custom_command(TARGET toa_launcher_mac POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "$<TARGET_BUNDLE_CONTENT_DIR:toa_launcher_mac>/Resources/launcher-ui"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/../ui"
            "$<TARGET_BUNDLE_CONTENT_DIR:toa_launcher_mac>/Resources/launcher-ui"
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:toa_launcher_mac>"
    COMMENT "launcher-ui into Tales of the Abyss.app, ad-hoc signature")
# cheats-jp: both built-in lists (cheats_list.h builtinTextJp), the page shows the chosen release's.
target_compile_definitions(toa_launcher_mac PRIVATE TOA_CHEATS_BOTH_LISTS)
target_sources(toa_launcher_mac PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src/cheats_crc_jp.cpp) # the JP page marks files made for another disc
# Import PCSX2 saves: the save formats are the game's own header, built for each release.
target_sources(toa_launcher_mac PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../save_import.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../save_import_jp.cpp)
target_include_directories(toa_launcher_mac PRIVATE "${CMAKE_SOURCE_DIR}/runtime/ps2xIOP/include")
