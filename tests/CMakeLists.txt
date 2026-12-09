#######################################
#  This file is part of easy_config.  #
#  Copyright (c) 2021-2026 Incloon    #
#  SPDX-License-Identifier: MIT       #
#######################################

include(FetchContent)

FetchContent_Declare(doctest
	GIT_REPOSITORY    https://github.com/doctest/doctest.git
	GIT_TAG           v2.4.12
	GIT_SHALLOW       TRUE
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
	ezcfg::ezcfg
	doctest::doctest
)

add_test (lexer_test test_set ${CMAKE_CURRENT_SOURCE_DIR}/lexis_sample.txt --dt-source-file=*lexer_test*)
add_test (interpreter_test test_set ${CMAKE_CURRENT_SOURCE_DIR}/test_struct_init.txt --dt-source-file=*interpreter_test*)
add_test(NAME numeric_test COMMAND test_set --dt-source-file=*numeric_test*)
add_test(NAME enum_test COMMAND test_set --dt-source-file=*enum_test*)
add_test(NAME serializer_test COMMAND test_set --dt-source-file=*serializer_test*)
add_test(NAME constructor_test COMMAND test_set --dt-source-file=*constructor_test*)
