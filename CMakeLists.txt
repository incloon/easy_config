#######################################
#  This file is part of easy_config.  #
#  Copyright (c) 2021-2026 Incloon    #
#  SPDX-License-Identifier: MIT       #
#######################################

cmake_minimum_required(VERSION 3.15)
project(easy_config VERSION 0.0.1 LANGUAGES CXX)

if(CMAKE_SYSTEM_NAME STREQUAL Linux)
	include(GNUInstallDirs)
endif()

add_library(interpreter INTERFACE)

target_include_directories(interpreter INTERFACE
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
	$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

target_compile_features(interpreter INTERFACE cxx_std_26)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	message(FATAL_ERROR "easy_config requires GCC 16.1 or newer with -freflection (C++26 P2996)")
endif()
if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16.1)
	message(FATAL_ERROR "easy_config requires GCC 16.1 or newer; found ${CMAKE_CXX_COMPILER_VERSION}")
endif()

target_compile_options(interpreter INTERFACE -freflection)

add_library(ezcfg::ezcfg ALIAS interpreter)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
	enable_testing()
	add_subdirectory(tests)
endif()
