cmake_minimum_required(VERSION 3.20)
project(ByteBufferCallee LANGUAGES C CXX)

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
add_library(buffer SHARED buffer.cpp buffer.def
    "${generated}/ByteBuffer.h" "${generated}/ByteBuffer_i.c")
target_include_directories(buffer PRIVATE "${generated}")
target_compile_features(buffer PRIVATE cxx_std_17)
target_compile_options(buffer PRIVATE /W4 /WX)
target_link_libraries(buffer PRIVATE uuid)
