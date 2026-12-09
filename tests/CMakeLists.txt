#######################################
#  This file is part of easy_config.  #
#  Copyright (c) 2021-2026 Incloon    #
#  SPDX-License-Identifier: MIT       #
#######################################

cmake_minimum_required(VERSION 3.15)
include(FetchContent)

FetchContent_Declare(doctest
	GIT_REPOSITORY    https://github.com/onqtam/doctest.git
	GIT_TAG           2.4.6
)

FetchContent_MakeAvailable(doctest)

#####################################################################

add_executable(test_set
	dt_frame_main.cpp
	lexer_test.cpp
	interpreter_test.cpp
	numeric_test.cpp
	enum_test.cpp
	serializer_test.cpp
	constructor_test.cpp
)

target_link_libraries(test_set PRIVATE
	interpreter
	doctest
)

target_compile_features(test_set PRIVATE cxx_std_26)

#####################################################################

add_test (lexer_test test_set ${CMAKE_CURRENT_SOURCE_DIR}/lexis_sample.txt --dt-source-file=*lexer_test*)
add_test (interpreter_test test_set ${CMAKE_CURRENT_SOURCE_DIR}/test_struct_init.txt --dt-source-file=*interpreter_test*)
add_test(NAME numeric_test COMMAND test_set --dt-source-file=*numeric_test*)
add_test(NAME enum_test COMMAND test_set --dt-source-file=*enum_test*)
add_test(NAME serializer_test COMMAND test_set --dt-source-file=*serializer_test*)
add_test(NAME constructor_test COMMAND test_set --dt-source-file=*constructor_test*)

add_custom_target(run_test ALL
	COMMAND ctest --output-on-failure -C $<CONFIG>
	DEPENDS
		test_set
)
