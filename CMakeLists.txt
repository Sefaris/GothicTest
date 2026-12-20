cmake_minimum_required(VERSION 3.21)

project(GothicTest VERSION 0.1.0 LANGUAGES C CXX)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    option(GOTHICTEST_BUILD_PLUGIN "Build the Windows DLL" ON)
    if(GOTHICTEST_BUILD_PLUGIN)
        if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
            message(FATAL_ERROR "Use the MSVC x86 toolchain for Gothic I and II")
        endif()
        set(UNION_SDK "${CMAKE_CURRENT_SOURCE_DIR}/vendor/template/dependencies/union" CACHE PATH "Union SDK directory containing union-api and gothic-api")
        if(NOT EXISTS "${UNION_SDK}/union-api/CMakeLists.txt" OR NOT EXISTS "${UNION_SDK}/gothic-api/CMakeLists.txt")
            message(FATAL_ERROR "Set UNION_SDK to union-plugin-template/dependencies/union including its submodules")
        endif()
        set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
        set(GOTHIC_API_G2A ON CACHE BOOL "" FORCE)
        foreach(other G1 G1A G2)
            set(GOTHIC_API_${other} OFF CACHE BOOL "" FORCE)
        endforeach()
        set(GENERATE_UNION_API_LIB ON CACHE BOOL "" FORCE)
        set(GENERATE_UNION_API_DLL OFF CACHE BOOL "" FORCE)
        add_subdirectory("${UNION_SDK}" sdk EXCLUDE_FROM_ALL)
    endif()
endif()

if(GOTHICTEST_BUILD_PLUGIN)
    enable_language(RC)
    include(cmake/Notices.cmake)
    set(adapter_sources
        Plugin.cpp Engine.hpp
        Session.cpp Session.hpp Playback.hpp
        Inspect.cpp Inspect.hpp GameEncoding.hpp
        Capture.cpp Capture.hpp
        Input.cpp Input.hpp
        Dialogue.cpp Dialogue.hpp
        Trade.cpp Trade.hpp
        WorldActions.cpp WorldActions.hpp
    )
    # The SDK definitions and shared pipe/capture code are linked once.
    # No engine-specific objects cross the adapter boundary.
    add_library(GothicTestClassic OBJECT ${adapter_sources})
    target_compile_features(GothicTestClassic PRIVATE cxx_std_17)
    target_compile_options(GothicTestClassic PRIVATE /utf-8 /wd4005)
    target_compile_definitions(GothicTestClassic PRIVATE GOTHICTEST_G1 __G1 UNION_MULTIPLATFORM)
    target_include_directories(GothicTestClassic PRIVATE $<TARGET_PROPERTY:gothic_api,INTERFACE_INCLUDE_DIRECTORIES>)
    target_link_libraries(GothicTestClassic PRIVATE union_api_lib)

    add_library(GothicTest SHARED ${adapter_sources} $<TARGET_OBJECTS:GothicTestClassic>
        Channel.cpp Channel.hpp CommandBuffer.hpp
        Protocol.cpp Protocol.hpp
        DxCapture.cpp DxCapture.hpp TestMouse.cpp
        "${CMAKE_CURRENT_BINARY_DIR}/Bridge.rc")
    target_compile_definitions(GothicTest PRIVATE __G1 UNION_MULTIPLATFORM)
    target_compile_features(GothicTest PRIVATE cxx_std_17)
    target_compile_options(GothicTest PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/wd4005>")
    target_link_libraries(GothicTest PRIVATE union)
    install(TARGETS GothicTest RUNTIME DESTINATION .)
endif()

if(BUILD_TESTING)
    add_executable(GothicProtocolTests tests/ProtocolTests.cpp Protocol.cpp)
    target_compile_features(GothicProtocolTests PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(GothicProtocolTests PRIVATE /W4 /utf-8)
    else()
        target_compile_options(GothicProtocolTests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME GothicProtocol COMMAND GothicProtocolTests)
endif()
