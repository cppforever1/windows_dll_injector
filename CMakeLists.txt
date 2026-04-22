cmake_minimum_required(VERSION 3.20)
project(windows_dll_injector VERSION 0.1.0 LANGUAGES CXX)

if(NOT WIN32)
	message(FATAL_ERROR "windows_dll_injector currently targets Windows only.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(WDI_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)
option(WDI_ENABLE_CLANG_TIDY "Enable clang-tidy if available" OFF)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/spdlog/CMakeLists.txt")
	message(FATAL_ERROR "Bundled spdlog dependency is missing. Expected folder: spdlog/")
endif()

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/spdlog/include/spdlog/version.h" SPDLOG_VERSION_HEADER)
string(REGEX MATCH "#define SPDLOG_VER_MAJOR ([0-9]+)" _spdlog_major_match "${SPDLOG_VERSION_HEADER}")
set(SPDLOG_VER_MAJOR_CMAKE "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define SPDLOG_VER_MINOR ([0-9]+)" _spdlog_minor_match "${SPDLOG_VERSION_HEADER}")
set(SPDLOG_VER_MINOR_CMAKE "${CMAKE_MATCH_1}")

if(NOT SPDLOG_VER_MAJOR_CMAKE STREQUAL "1" OR SPDLOG_VER_MINOR_CMAKE VERSION_LESS "17")
	message(FATAL_ERROR "Expected bundled spdlog >= 1.17.x")
endif()

add_subdirectory(spdlog)

add_executable(${PROJECT_NAME}
	main.cpp
	Injector.cpp
)
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(${PROJECT_NAME} PRIVATE spdlog::spdlog)

if(MSVC)
	target_compile_options(${PROJECT_NAME} PRIVATE /W4 /permissive- /EHsc)
	if(WDI_WARNINGS_AS_ERRORS)
		target_compile_options(${PROJECT_NAME} PRIVATE /WX)
	endif()
else()
	target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
	if(WDI_WARNINGS_AS_ERRORS)
		target_compile_options(${PROJECT_NAME} PRIVATE -Werror)
	endif()
endif()

if(WDI_ENABLE_CLANG_TIDY)
	find_program(CLANG_TIDY_EXE NAMES clang-tidy)
	if(CLANG_TIDY_EXE)
		set_target_properties(${PROJECT_NAME} PROPERTIES CXX_CLANG_TIDY "${CLANG_TIDY_EXE}")
	endif()
endif()

include(CTest)
enable_testing()

add_executable(injector_unit_tests
	tests/InjectorAppTests.cpp
	Injector.cpp
)
target_include_directories(injector_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(injector_unit_tests PRIVATE spdlog::spdlog)

if(MSVC)
	target_compile_options(injector_unit_tests PRIVATE /W4 /permissive- /EHsc)
	if(WDI_WARNINGS_AS_ERRORS)
		target_compile_options(injector_unit_tests PRIVATE /WX)
	endif()
else()
	target_compile_options(injector_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
	if(WDI_WARNINGS_AS_ERRORS)
		target_compile_options(injector_unit_tests PRIVATE -Werror)
	endif()
endif()

add_test(NAME injector_unit_tests COMMAND injector_unit_tests)

# --- Doxygen Documentation ---
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
	add_custom_target(doc
		COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile
		WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
		COMMENT "Generating API documentation with Doxygen"
		VERBATIM)
endif()

# --- CPack Packaging ---
include(CPack)



