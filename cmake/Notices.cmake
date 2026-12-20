# Embed the notices in the standalone DLL, including for a direct release download.
get_target_property(union_source union_api_lib SOURCE_DIR)
get_target_property(gothic_source gothic_api SOURCE_DIR)
set(notices "")
foreach(license IN ITEMS
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
        "${union_source}/LICENSE"
        "${gothic_source}/LICENSE"
        "${union_source}/dependencies/detours/LICENSE.md"
        "${union_source}/dependencies/zlib/LICENSE"
        "${union_source}/dependencies/ogg/COPYING"
        "${union_source}/dependencies/vorbis/COPYING")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${license}")
    file(READ "${license}" notice)
    get_filename_component(component_dir "${license}" DIRECTORY)
    get_filename_component(component "${component_dir}" NAME)
    if(component_dir STREQUAL CMAKE_CURRENT_SOURCE_DIR)
        set(component "GothicTest")
    endif()
    string(APPEND notices "${component}\n\n${notice}\n\n")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Notices.txt" CONTENT "@notices@" @ONLY)
configure_file(cmake/Bridge.rc.in Bridge.rc @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/Bridge.rc" PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/Notices.txt")
