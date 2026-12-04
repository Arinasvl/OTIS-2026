cmake_minimum_required(VERSION 3.14)
project(task_03 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# compile_commands.json нужен SonarQube (CFamily анализатор).
# Работает с генераторами Ninja / Unix Makefiles (не с Visual Studio).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_COVERAGE "Включить сбор покрытия кода (gcc/clang)" OFF)
option(BUILD_TESTING_TASK "Собирать тесты" ON)

# ==========================================
# Предупреждения компилятора
# ==========================================
function(task03_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    if(ENABLE_COVERAGE AND NOT MSVC)
        target_compile_options(${target} PRIVATE --coverage -O0 -g)
        target_link_options(${target} PRIVATE --coverage)
    endif()
endfunction()

# ==========================================
# 1. БИБЛИОТЕКА С ЛОГИКОЙ (компилируется один раз)
# ==========================================
add_library(task_03_core STATIC
    src/pid_controller.cpp
    src/simulation.cpp
)
target_include_directories(task_03_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
task03_set_warnings(task_03_core)

# ==========================================
# 2. ОСНОВНАЯ ПРОГРАММА
# ==========================================
add_executable(task_03 src/main.cpp)
target_link_libraries(task_03 PRIVATE task_03_core)
task03_set_warnings(task_03)

# ==========================================
# 3. ТЕСТЫ (Google Test)
# ==========================================
if(BUILD_TESTING_TASK)
    enable_testing()

    # Единая динамическая CRT для MSVC
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/googletest/CMakeLists.txt")
        add_subdirectory(third_party/googletest)
    else()
        # Если папки нет в репозитории (например, в GitHub Actions) — скачиваем
        include(FetchContent)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
        )
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(task_03_tests
        test/test_pid.cpp
        test/test_models.cpp
        test/test_simulation.cpp
    )
    target_link_libraries(task_03_tests PRIVATE task_03_core gtest gtest_main)
    task03_set_warnings(task_03_tests)

    add_test(NAME Task03Tests COMMAND task_03_tests)
endif()
