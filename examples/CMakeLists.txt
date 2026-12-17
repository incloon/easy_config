foreach(example IN ITEMS beat pipeline tiles reload)
	add_executable(${example} ${example}.cpp)
	target_link_libraries(${example} PRIVATE ezcfg::ezcfg)
endforeach()
