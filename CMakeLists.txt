cmake_minimum_required(VERSION 3.21)

project(GothicTest VERSION 0.1.27 LANGUAGES C CXX)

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
        src/Plugin.cpp src/Engine.hpp src/WorldChange.hpp
        src/Session.cpp src/Session.hpp src/Playback.hpp src/TitleMenu.cpp
        src/SaveSlots.cpp src/SaveSlots.hpp src/SaveEvidence.hpp
        src/WorldView.cpp src/WorldView.hpp
        src/JournalMenu.cpp src/JournalMenu.hpp src/StatusMenu.cpp
        src/Inspect.cpp src/Inspect.hpp src/NpcFrame.cpp src/Appearance.cpp src/Observation.hpp src/AlphaStats.hpp src/GameEncoding.hpp
        src/LiveCombat.cpp src/LiveCombat.hpp src/AttackWindow.hpp
        src/LiveWorld.cpp src/LiveWorld.hpp src/LivePassage.cpp src/LiveHits.hpp src/LiveHits.cpp
        src/LiveItems.cpp src/LiveItems.hpp src/ItemPlacement.hpp src/WeaponState.hpp
        src/PhysicalMouse.hpp src/LocalGeometry.hpp
        src/CommandCards.hpp src/CommandCards.cpp src/CardQueue.hpp src/Labels.hpp
        src/Waypoints.cpp src/Waypoints.hpp src/PathSearch.hpp
        src/LiveInteraction.cpp src/LiveInteraction.hpp
        src/LiveEvents.cpp src/LiveEvents.hpp src/DialogueTape.hpp src/PlayerActions.cpp
        src/LiveGeneration.cpp src/LiveGeneration.hpp
        src/LiveStory.cpp src/LiveStory.hpp
        src/Capture.cpp src/Capture.hpp
        src/LoadingCapture.cpp src/LoadingCapture.hpp
        src/Input.cpp src/Input.hpp src/HeldInput.hpp
        src/VirtualMouse.cpp src/VirtualMouse.hpp
        src/Dialogue.cpp src/Dialogue.hpp
        src/Trade.cpp src/Trade.hpp
        src/Inventory.cpp src/Inventory.hpp src/Plunder.hpp
        src/WorldActions.cpp src/WorldActions.hpp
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
        src/PublicModal.cpp src/PublicModal.hpp src/PublicFixture.hpp src/PublicPointer.hpp
        src/Channel.cpp src/Channel.hpp src/CommandBuffer.hpp
        src/ShutdownTrace.cpp src/ShutdownTrace.hpp
        src/Protocol.cpp src/Protocol.hpp
        src/Frame.hpp src/VideoRecorder.cpp src/VideoRecorder.hpp
        src/GameAudio.cpp src/GameAudio.hpp src/AudioBuffer.hpp src/MediaError.hpp
        src/DxCapture.cpp src/DxCapture.hpp src/TestMouse.cpp
        "${CMAKE_CURRENT_BINARY_DIR}/Bridge.rc")
    target_compile_definitions(GothicTest PRIVATE __G1 UNION_MULTIPLATFORM)
    target_compile_features(GothicTest PRIVATE cxx_std_17)
    target_compile_options(GothicTest PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/wd4005>")
    target_link_libraries(GothicTest PRIVATE union mfplat mfreadwrite mfuuid ole32 mmdevapi delayimp)
    target_link_options(GothicTest PRIVATE /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll /DELAYLOAD:mmdevapi.dll)
    foreach(adapter GothicTest GothicTestClassic)
        target_compile_definitions(${adapter} PRIVATE GT_BRIDGE_VERSION="${PROJECT_VERSION}")
    endforeach()
    install(TARGETS GothicTest RUNTIME DESTINATION .)
endif()

if(BUILD_TESTING)
    add_executable(GothicProtocolTests tests/ProtocolTests.cpp src/Protocol.cpp)
    target_include_directories(GothicProtocolTests PRIVATE src)
    target_compile_features(GothicProtocolTests PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(GothicProtocolTests PRIVATE /W4 /utf-8)
    else()
        target_compile_options(GothicProtocolTests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME GothicProtocol COMMAND GothicProtocolTests)
    foreach(feature ItemPlacement WeaponState PhysicalMouse LocalGeometry CardQueue WorldChange VirtualMouse SaveEvidence MobSafety Observation PublicModal PublicFixture CaptureEvidence)
        set(target Gothic${feature}Tests)
        add_executable(${target} tests/${feature}Tests.cpp)
        if(feature STREQUAL "VirtualMouse")
            target_sources(${target} PRIVATE src/Protocol.cpp)
        endif()
        target_include_directories(${target} PRIVATE src)
        target_compile_features(${target} PRIVATE cxx_std_17)
        if(MSVC)
            target_compile_options(${target} PRIVATE /W4 /WX /utf-8 /UNDEBUG)
        else()
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
        endif()
        add_test(NAME Gothic${feature} COMMAND ${target})
    endforeach()
endif()
