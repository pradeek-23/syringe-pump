cmake_minimum_required(VERSION 3.20)

# --------------------------------------------------
# TWO BUILD MODES:
#
# MODE 1 - Firmware (on board):
#   west build -b nucleo_g474re
#
# MODE 2 - Host tests (on PC):
#   mkdir build_test && cd build_test
#   cmake -DUNIT_TEST=ON ..
#   make
#   ./syringe_pump_tests
# --------------------------------------------------

if(NOT DEFINED UNIT_TEST)
    # ------------------------------------------------
    # FIRMWARE BUILD — Zephyr for NUCLEO-G474RE
    # ------------------------------------------------
    find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
    project(syringe_pump_task_1 VERSION 1.0 LANGUAGES CXX)

    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)

    target_sources(app PRIVATE
        src/main.cpp
        src/CommandParser.cpp
        src/VolumeTracker.cpp
        src/AlarmManager.cpp
        src/LEDNotifier.cpp
        src/BuzzerNotifier.cpp
        src/PumpStateMachine.cpp
    )

    target_include_directories(app PRIVATE include)

else()
    # ------------------------------------------------
    # HOST TEST BUILD — GTest on your PC
    # ------------------------------------------------
    project(syringe_pump_tests VERSION 1.0 LANGUAGES CXX)

    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)

    # Coverage flags
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --coverage -O0 -g")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --coverage")

    # UNIT_TEST macro — switches hw stubs on in source files
    add_definitions(-DUNIT_TEST)

    # Find GTest
    find_package(GTest REQUIRED)

    # All module source files (same code, compiled for PC)
    set(SOURCES
        src/CommandParser.cpp
        src/VolumeTracker.cpp
        src/AlarmManager.cpp
        src/LEDNotifier.cpp
        src/BuzzerNotifier.cpp
        src/PumpStateMachine.cpp
    )

    # All test files
    set(TEST_SOURCES
        tests/test_CommandParser.cpp
        tests/test_VolumeTracker.cpp
        tests/test_AlarmManager.cpp
        tests/test_PumpStateMachine.cpp
    )

    add_executable(syringe_pump_tests
        ${SOURCES}
        ${TEST_SOURCES}
    )

    target_include_directories(syringe_pump_tests PRIVATE
        include
        tests/stubs
    )

    target_link_libraries(syringe_pump_tests
        GTest::GTest
        GTest::Main
    )

endif()
