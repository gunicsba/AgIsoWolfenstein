cmake_minimum_required(VERSION 3.16)
project(AgIsoWolfeinstein LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CAN_DRIVER)
  set(CAN_DRIVER "ProemionCANlink")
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
  AgIsoWolfeinstein
  src/main.cpp src/Game.cpp src/VTGameClient.cpp
  ${can_stack_SOURCE_DIR}/examples/common/create_can_driver.cpp)
target_include_directories(AgIsoWolfeinstein
                           PRIVATE ${can_stack_SOURCE_DIR}/examples/common)
target_link_libraries(
  AgIsoWolfeinstein PRIVATE isobus::Isobus isobus::HardwareIntegration
                            isobus::Utility Threads::Threads)
add_custom_command(
  TARGET AgIsoWolfeinstein
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/pool/wolf.iop
          $<TARGET_FILE_DIR:AgIsoWolfeinstein>/wolf.iop)

enable_testing()
add_executable(game_test tests/game_test.cpp src/Game.cpp)
target_include_directories(game_test PRIVATE src)
add_test(NAME game_test COMMAND game_test)
