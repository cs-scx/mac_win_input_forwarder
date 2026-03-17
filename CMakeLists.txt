cmake_minimum_required(VERSION 4.1)
project(untitled)

set(CMAKE_CXX_STANDARD 20)

add_executable(input_forwarder
	main.cpp
	net.cpp
	protocol.cpp
)

target_include_directories(input_forwarder PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if(APPLE)
	target_sources(input_forwarder PRIVATE mac_capture.cpp)
	target_link_libraries(input_forwarder "-framework ApplicationServices")
endif()

if(WIN32)
	target_sources(input_forwarder PRIVATE win_inject.cpp)
	target_link_libraries(input_forwarder ws2_32 user32)
endif()

add_executable(protocol_test
	tests/protocol_test.cpp
	protocol.cpp
)
target_include_directories(protocol_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if(WIN32)
	target_link_libraries(protocol_test ws2_32)
endif()

enable_testing()
add_test(NAME protocol_test COMMAND protocol_test)
