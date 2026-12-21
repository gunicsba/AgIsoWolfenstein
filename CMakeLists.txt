cmake_minimum_required(VERSION 3.16)
project(
  AgIsoWolfenstein
  VERSION 0.1.2
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# So that the program runs without the Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT CAN_DRIVER)
  set(CAN_DRIVER "ProemionCANlink")
  if(MSVC)
    list(
      APPEND
      CAN_DRIVER
      "WindowsPCANBasic"
      "WindowsCandleLight"
      "WindowsKvaserCANlib"
      "WindowsInnoMakerUSB2CAN"
      "TouCAN"
      "SYS_TEC"
      "CANsub")
  elseif(APPLE)
    list(APPEND CAN_DRIVER "MacCANPCAN")
  elseif(UNIX)
    list(APPEND CAN_DRIVER "SocketCAN")
  endif()
endif()

# The commit AgIsoVirtualTerminal uses, with the CANlink driver in it
include(FetchContent)
FetchContent_Declare(
  can_stack
  GIT_REPOSITORY https://github.com/gunicsba/AgIsoStack-plus-plus.git
  GIT_TAG fbda839efdb0a029bb6c98f7868ea8186adde456)
FetchContent_MakeAvailable(can_stack)
find_package(Threads REQUIRED)

add_executable(
  AgIsoWolfenstein
  src/main.cpp src/CanAdapters.cpp src/Game.cpp src/SceneRenderer.cpp
  src/VTGameClient.cpp src/VectorCanPlugin.cpp src/ControlWindow.cpp)
target_include_directories(AgIsoWolfenstein
                           PRIVATE ${can_stack_SOURCE_DIR}/examples/common)
target_link_libraries(
  AgIsoWolfenstein PRIVATE isobus::Isobus isobus::HardwareIntegration
                            isobus::Utility Threads::Threads)
target_compile_definitions(AgIsoWolfenstein
                           PRIVATE GAME_VERSION="${PROJECT_VERSION}")
if(MSVC)
  target_sources(AgIsoWolfenstein PRIVATE src/AgIsoWolfenstein.manifest)
  # So that the game starts without the drivers of adapters that aren't there
  target_link_libraries(AgIsoWolfenstein PRIVATE delayimp)
  target_link_options(
    AgIsoWolfenstein PRIVATE /DELAYLOAD:PCANBasic.dll /DELAYLOAD:canal.dll
    /DELAYLOAD:USBCAN64.dll /DELAYLOAD:InnoMakerUsb2CanLib.dll)
endif()
add_custom_command(
  TARGET AgIsoWolfenstein
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/pool/wolf.iop
          $<TARGET_FILE_DIR:AgIsoWolfenstein>/wolf.iop)

enable_testing()
add_executable(game_test tests/game_test.cpp src/Game.cpp)
target_include_directories(game_test PRIVATE src)
add_test(NAME game_test COMMAND game_test)
