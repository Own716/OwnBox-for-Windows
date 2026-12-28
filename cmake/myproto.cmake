if (CMAKE_CROSSCOMPILING AND HOST_SPB)
    # Use the same bundled compiler built for the host, not a target executable.
    add_executable(spb-protoc IMPORTED)
    set_property(TARGET spb-protoc PROPERTY IMPORTED_LOCATION "${HOST_SPB}")
    add_library(spb-proto INTERFACE)
    target_include_directories(spb-proto INTERFACE "${CMAKE_SOURCE_DIR}/3rdparty/simple-protobuf/include")
    include(3rdparty/simple-protobuf/cmake/spb_protobuf.cmake)
else()
    add_subdirectory(3rdparty/simple-protobuf)
endif()

spb_protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS core/gen/libcore.proto)

add_library(myproto STATIC ${PROTO_SRCS} ${PROTO_HDRS})
target_link_libraries(myproto
        PUBLIC
        spb-proto
        )
