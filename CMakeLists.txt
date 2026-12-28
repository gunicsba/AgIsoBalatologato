# Bale pusher on the Virtual Terminal: cmake -S . -B build && cmake --build build --config Release
cmake_minimum_required(VERSION 3.18)
project(Balatologato CXX C)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
set(CAN_DRIVER "ProemionCANlink" CACHE STRING "" FORCE)
# 03986d4a or newer is needed: before that, a pool given as a std::vector was never uploaded (#1093)
FetchContent_Declare(AgIsoStack GIT_REPOSITORY https://github.com/Open-Agriculture/AgIsoStack-plus-plus.git GIT_TAG 7518c62)
FetchContent_MakeAvailable(AgIsoStack)
find_package(Threads REQUIRED)

add_executable(Balatologato main.cpp)
target_link_libraries(Balatologato PRIVATE isobus::Isobus isobus::HardwareIntegration isobus::Utility Threads::Threads)
add_custom_command(TARGET Balatologato POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/levels.txt $<TARGET_FILE_DIR:Balatologato>)

# Needs no CAN stack: checks the rules and that every level can be solved
add_executable(game_test tests/game_test.cpp)
if(MSVC)
  target_compile_options(Balatologato PRIVATE /utf-8)
  target_compile_options(game_test PRIVATE /utf-8)
endif()
enable_testing()
add_test(NAME game COMMAND game_test ${CMAKE_CURRENT_SOURCE_DIR}/levels.txt)
