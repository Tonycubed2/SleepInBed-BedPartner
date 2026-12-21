cmake_minimum_required(VERSION 3.21)

project(SleepInBedSKSE VERSION 1.4.1 LANGUAGES CXX)

if("${PROJECT_SOURCE_DIR}" STREQUAL "${PROJECT_BINARY_DIR}")
	message(FATAL_ERROR "in-source builds are not allowed")
endif()

# CommonLibSSE-NG source tree (alandtse fork, same one DeliriumGate builds against)
if(DEFINED ENV{CommonLibSSEPath_NG} AND IS_DIRECTORY "$ENV{CommonLibSSEPath_NG}")
	set(COMMONLIB_DIR "$ENV{CommonLibSSEPath_NG}")
else()
	set(COMMONLIB_DIR "C:/dllmaker/CommonLibSSE-NG")
endif()
message(STATUS "Using CommonLibSSE-NG from: ${COMMONLIB_DIR}")

set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR ON CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)

add_subdirectory("${COMMONLIB_DIR}" CommonLibSSE EXCLUDE_FROM_ALL)

# MinHook: the mod's detours on the game's bed / package code
find_package(minhook CONFIG REQUIRED)

# SimpleIni: header-only, reads and writes SleepInBedSKSE.ini
find_path(SIMPLEINI_INCLUDE_DIRS "SimpleIni.h" REQUIRED)

add_library(${PROJECT_NAME} SHARED
	src/Main.cpp
	src/Bed.cpp
	src/BedAccess.cpp
	src/Campfire.cpp
	src/Detours.cpp
	src/Followers.cpp
	src/Hearthfire.cpp
	src/Input.cpp
	src/Menu.cpp
	src/ScriptedMove.cpp
	src/Settings.cpp
	src/SleepPackage.cpp
	src/Sleepwear.cpp
	src/Undress.cpp
	include/PCH.h
	include/Bed.h
	include/BedAccess.h
	include/Bedtime.h
	include/Campfire.h
	include/Detours.h
	include/Followers.h
	include/Hearthfire.h
	include/Input.h
	include/Menu.h
	include/ScopedFlag.h
	include/ScriptedMove.h
	include/Settings.h
	include/SKSEMenuFramework.h
	include/SleepPackage.h
	include/Sleepwear.h
	include/Undress.h
)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)

target_include_directories(${PROJECT_NAME}
	PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}/include"
		"${SIMPLEINI_INCLUDE_DIRS}"
)

target_compile_definitions(${PROJECT_NAME}
	PRIVATE
		UNICODE
		_UNICODE
		NOMINMAX
		WIN32_LEAN_AND_MEAN
		_SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
)

target_compile_options(${PROJECT_NAME}
	PRIVATE
		/permissive-
		/Zc:preprocessor
		/EHsc
		/utf-8
		/MP
		$<$<CONFIG:Release>:/Zi>
)

target_link_options(${PROJECT_NAME}
	PRIVATE
		$<$<CONFIG:Release>:/DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO>
)

# PCH.h is loaded before every source file: CommonLib needs the std headers, and must come before windows.h
target_precompile_headers(${PROJECT_NAME} PRIVATE include/PCH.h)

target_link_libraries(${PROJECT_NAME} PRIVATE CommonLibSSE::CommonLibSSE minhook::minhook)

# No automatic copy: the finished DLL and PDB stay in build\Release\
