cmake_minimum_required(VERSION 3.20)
project(TideforgeServer LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
find_package(Threads REQUIRED)
find_path(BOOST_INCLUDE_DIR boost/beast.hpp HINTS "${BOOST_ROOT}" "$ENV{BOOST_ROOT}" PATH_SUFFIXES include REQUIRED)
set(SIM "${CMAKE_CURRENT_SOURCE_DIR}/../src")
add_compile_definitions(TIDEFORGE_PVP_SERVER)
if(MSVC)
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus /EHsc /bigobj /W4 /wd4201)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 BOOST_ALL_NO_LIB)
endif()

# Deliberately independent of the desktop build. No SDL, DirectX, player
# profiles, Python runtime, arena executables, saves or scripts on this path.
set(rules world frontline intel blitz mining economic_ai continuity protocols
    field_ai doctrine objectives strategic game flight champions infantry combat
    opponent rival exhibition theater transport)
list(TRANSFORM rules PREPEND "${SIM}/")
list(TRANSFORM rules APPEND ".cpp")
add_library(match_rules STATIC ${rules})
target_include_directories(match_rules PUBLIC "${SIM}")

add_library(matches STATIC match.cpp "${SIM}/pvp/orders.cpp" "${SIM}/pvp/state.cpp")
target_link_libraries(matches PUBLIC match_rules)
add_executable(TideforgeServer main.cpp)
target_compile_definitions(TideforgeServer PRIVATE BOOST_ERROR_CODE_HEADER_ONLY)
target_include_directories(TideforgeServer SYSTEM PRIVATE "${BOOST_INCLUDE_DIR}")
target_link_libraries(TideforgeServer PRIVATE matches Threads::Threads)
if(MSVC AND CMAKE_GENERATOR MATCHES "Ninja")
    # Localized /showIncludes diagnostics sometimes hide header changes.
    # Both standalone and bundled servers must use the current wire layout.
    set(shared_headers "${SIM}/pvp/wire.hpp" "${SIM}/pvp/orders.hpp" "${SIM}/pvp/state.hpp")
    set_property(SOURCE ${rules} main.cpp match.cpp tests.cpp "${SIM}/pvp/state.cpp" "${SIM}/pvp/orders.cpp"
        APPEND PROPERTY OBJECT_DEPENDS "${SIM}/game.hpp;${SIM}/campaign_types.hpp")
    set_property(SOURCE main.cpp match.cpp tests.cpp APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/match.hpp;${SIM}/pvp/lan.hpp;${shared_headers}")
    set_property(SOURCE "${SIM}/pvp/state.cpp" "${SIM}/pvp/orders.cpp" APPEND PROPERTY OBJECT_DEPENDS
        "${shared_headers}")
    set_property(SOURCE ${rules} APPEND PROPERTY OBJECT_DEPENDS "${SIM}/player_seats.hpp;${SIM}/world.hpp")
    set_property(SOURCE "${SIM}/world.cpp" APPEND PROPERTY OBJECT_DEPENDS "${SIM}/north_coast.inl")
endif()
if(WIN32)
    target_link_libraries(TideforgeServer PRIVATE ws2_32 mswsock bcrypt)
endif()
install(TARGETS TideforgeServer RUNTIME DESTINATION .)
install(FILES LICENSE-Boost.txt DESTINATION .)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    install(FILES README.md smoke.py DESTINATION .)
    install(DIRECTORY deploy DESTINATION .)
endif()
include(CTest)
if(BUILD_TESTING)
    add_executable(server_tests tests.cpp)
    target_link_libraries(server_tests PRIVATE matches)
    add_test(NAME authoritative_match COMMAND server_tests)
endif()
