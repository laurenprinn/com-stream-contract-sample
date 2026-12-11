cmake_minimum_required(VERSION 3.20)
project(ByteBufferCaller LANGUAGES C)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use an x64 MSVC developer environment.")
endif()
find_program(MIDL_EXECUTABLE midl REQUIRED)
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${generated}")
add_custom_command(
    OUTPUT "${generated}/ByteBuffer.h" "${generated}/ByteBuffer_i.c"
    COMMAND "${MIDL_EXECUTABLE}" /nologo /env x64 /notlb
        /h ByteBuffer.h /iid ByteBuffer_i.c /out "${generated}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../contract/ByteBuffer.idl"
    DEPENDS "../contract/ByteBuffer.idl"
    VERBATIM)
add_executable(caller main.c
    "${generated}/ByteBuffer.h" "${generated}/ByteBuffer_i.c")
target_include_directories(caller PRIVATE "${generated}")
target_compile_options(caller PRIVATE /W4 /WX)
target_link_libraries(caller PRIVATE ole32 uuid)
