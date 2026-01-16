cmake_minimum_required(VERSION 3.10)
project(isp-server C)

set(CMAKE_C_STANDARD 11)

option(SIM "Simulation mode" OFF)
option(USE_STATIC "Link the executable statically" OFF)

file(GLOB _ALL_SOURCES_ src/*.c)

set(SOURCES "")
foreach(SRC_FILE IN LISTS _ALL_SOURCES_)
    if(NOT SRC_FILE MATCHES "\\.sim\\.c$")
        if(SIM)
            string(REGEX REPLACE "\\.c$" ".sim.c" SIM_FILE ${SRC_FILE})
            if(EXISTS ${SIM_FILE})
                list(APPEND SOURCES ${SIM_FILE})
            else()
                list(APPEND SOURCES ${SRC_FILE})
            endif()
        else()
            list(APPEND SOURCES ${SRC_FILE})
        endif()
    endif()
endforeach()

set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -O2 -s")

if(USE_STATIC)
	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")
endif()

set(CMAKE_BUILD_TYPE Release)

add_executable(isp-server ${SOURCES})

target_include_directories(isp-server PRIVATE ${CMAKE_SOURCE_DIR}/inc)
target_link_libraries(isp-server PRIVATE z)
