cmake_minimum_required(VERSION 3.22)

project(RTP-Server CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_options(-pie -Wall -pthread)
if(CMAKE_BUILD_TYPE STREQUAL "Release")
	add_compile_options(-O2)
elseif(SANITIZE STREQUAL "Thread")
	set(compile_options "-fsanitize=thread")
else()
	set(compile_options "-fsanitize=address,undefined")
endif()

add_compile_options(${compile_options})
add_link_options(${compile_options})

set(media_directory ${CMAKE_BINARY_DIR}/media)
add_compile_definitions("MEDIA_DIRECTORY=\"${media_directory}\"")

# Source Files
set(source_dir src)

add_executable(${CMAKE_PROJECT_NAME})

set(source_files
	main.cpp)

target_include_directories(${CMAKE_PROJECT_NAME}
	PRIVATE
		${CMAKE_SOURCE_DIR}/src)

foreach(path ${source_files})
	target_sources(${CMAKE_PROJECT_NAME} PRIVATE "${source_dir}/${path}")
endforeach()

# Libraries
set(server_files
	Server.cpp
	dispatch.cpp
	Connection.cpp
	Exception.cpp
	Media.cpp
	RTSPRequest.cpp
	RTSPResponse.cpp
	RTPPacket.cpp
	RTPTransport.cpp
	Session.cpp
	Stream.cpp
	Track.cpp
	UDP.cpp)

set(util_files
	misc.cpp
	Defer.cpp
	RingBuffer.cpp
	NPT.cpp)

foreach(lib Server;util)
	add_library(${lib})

	target_include_directories(${lib}
		PRIVATE
			${CMAKE_SOURCE_DIR}/src)

	string(TOLOWER ${lib} lib_lower)

	foreach(path ${${lib_lower}_files})
		target_sources(${lib} PRIVATE "${source_dir}/${lib}/${path}")
	endforeach()

	target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ${lib})
endforeach()

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE
	avformat
	avcodec
	avutil)

# Tests
if (BUILD_TESTS)
	add_subdirectory(test)
endif()

# Compile Commands
execute_process(COMMAND
	${CMAKE_COMMAND} -E create_symlink ${CMAKE_BINARY_DIR}/compile_commands.json ${CMAKE_SOURCE_DIR}/compile_commands.json)

# Media
execute_process(COMMAND
	${CMAKE_COMMAND} -E create_symlink ${CMAKE_SOURCE_DIR}/media ${MEDIA_DIRECTORY})
