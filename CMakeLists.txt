cmake_minimum_required(VERSION 3.20)
project(NetMux VERSION 0.1.108 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Generate compile_commands.json so clangd/pi-lens resolve project include paths.
# Without this, the linter reports "'Timer.hpp' file not found" and cascades
# "unknown type name 'Timer'" errors even though MSVC builds cleanly.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Driver Support (Optional)
option(ENABLE_INTERCEPTION "Enable Interception driver support" OFF)
option(ENABLE_VIGEM "Enable ViGEmBus driver support" OFF)

# Native Driver Support
option(NETMUX_USE_NATIVE_DRIVERS "Link against native Interception/ViGEm SDKs" OFF)
if(NETMUX_USE_NATIVE_DRIVERS)
    add_definitions(-DNETMUX_USE_NATIVE_DRIVERS)
endif()

# Library files
set(LIB_SOURCES
    src/DriverInterface.cpp
    src/WaylandPortalManager.cpp
    src/InputEngine.cpp
    src/NetworkManager.cpp
    src/OverlayEngine.cpp
    src/ConfigManager.cpp
    src/Timer.cpp
    src/NetMuxFramework.cpp
    src/SyncModule.cpp
    src/Logger.cpp
    src/FileTransferEngine.cpp
    src/ClipboardModule.cpp
    src/ClipboardHistory.cpp
    src/CursorTheme.cpp
    src/Whiteboard.cpp
    src/WhiteboardSync.cpp
    src/ChunkedReassembler.cpp
    src/WindowsService.cpp
    src/UpdateFeedBuilder.cpp
    src/VoiceOverlay.cpp
    src/DeltaPatcher.cpp
    src/UpdateManifest.cpp
    src/UpdatePlanner.cpp
    src/UpdateInstaller.cpp
    src/DragDropSession.cpp
    src/DragDropTransfer.cpp
    src/SessionRecorder.cpp
    src/CommandPalette.cpp
    src/D3D11Overlay.cpp
    src/AuthModule.cpp
    src/AuthService.cpp
    src/PacketSerializer.cpp
    src/WebRTCManager.cpp
    src/DesktopCapture.cpp
    src/WebcamCapture.cpp
    src/VideoEncoder.cpp
    src/VideoDecoder.cpp
    src/SpatialViewport.cpp
    src/WebcamCapture.cpp
    src/SystemTray.cpp
    src/TelemetryServer.cpp
)

# Library
add_library(NetMuxLib STATIC ${LIB_SOURCES})
target_include_directories(NetMuxLib PUBLIC include)

# Executable
add_executable(NetMux src/main.cpp)
target_link_libraries(NetMux NetMuxLib)
target_include_directories(NetMux PRIVATE include)

# Windows specific libraries
if(WIN32)
    add_definitions(-DNOMINMAX)
    target_link_libraries(NetMuxLib user32 gdi32 d3d11 dxgi ws2_32 d3dcompiler bcrypt mfplat mfreadwrite mfuuid mf wmcodecdspuuid shell32 advapi32)

    if(ENABLE_INTERCEPTION)
        # Vendored Interception SDK lives in third_party/interception (x64 lib).
        set(INTERCEPTION_SDK_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/interception)
        find_library(INTERCEPTION_LIB interception
            PATHS ${INTERCEPTION_SDK_DIR}/lib/x64
            NO_DEFAULT_PATH)
        if(INTERCEPTION_LIB)
            target_link_libraries(NetMuxLib ${INTERCEPTION_LIB})
            target_include_directories(NetMuxLib PRIVATE ${INTERCEPTION_SDK_DIR}/include)
            target_compile_definitions(NetMuxLib PRIVATE USE_INTERCEPTION)
            message(STATUS "Interception SDK: ${INTERCEPTION_LIB}")
        endif()
    endif()

    if(ENABLE_VIGEM)
        find_package(ViGEmClient QUIET)
        if(ViGEmClient_FOUND)
            target_link_libraries(NetMuxLib ViGEmClient::ViGEmClient)
            target_compile_definitions(NetMuxLib PRIVATE USE_VIGEM)
        endif()
    endif()
endif()

# Linux specific libraries
if(UNIX AND NOT APPLE)
    find_package(OpenSSL REQUIRED)
    find_package(X11 REQUIRED)
    target_link_libraries(NetMuxLib OpenSSL::Crypto ${X11_LIBRARIES})
    target_include_directories(NetMuxLib PRIVATE ${X11_INCLUDE_DIR})
endif()

# Tests
enable_testing()
add_executable(NetMuxTests
    tests/test_main.cpp
    tests/test_auth.cpp
    tests/test_auth_service.cpp
    tests/test_multi_client.cpp
    tests/test_stress.cpp
    tests/test_network.cpp
    tests/test_sync.cpp
    tests/test_input.cpp
    tests/test_clipboard.cpp
    tests/test_sync_consistency.cpp
    tests/test_sync_detailed.cpp
    tests/test_file_transfer.cpp
)
target_link_libraries(NetMuxTests NetMuxLib)
add_test(NAME CoreTests COMMAND NetMuxTests)
