find_package(PkgConfig REQUIRED)
find_package(absl CONFIG QUIET)
find_package(utf8_range CONFIG QUIET)
find_package(Protobuf CONFIG QUIET)
if(NOT TARGET protobuf::libprotobuf)
  find_package(Protobuf REQUIRED)
endif()
pkg_check_modules(MOSQUITTO REQUIRED libmosquitto)
pkg_check_modules(SYSTEMD libsystemd)

set(PROTO_SRC "${CMAKE_SOURCE_DIR}/proto/telemetry.proto")
set(PROTO_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${PROTO_GEN_DIR}")
if(TARGET protobuf::protoc)
  set(COMPANION_PROTOC protobuf::protoc)
elseif(Protobuf_PROTOC_EXECUTABLE)
  set(COMPANION_PROTOC "${Protobuf_PROTOC_EXECUTABLE}")
else()
  find_program(COMPANION_PROTOC protoc REQUIRED)
endif()
add_custom_command(
  OUTPUT "${PROTO_GEN_DIR}/telemetry.pb.cc" "${PROTO_GEN_DIR}/telemetry.pb.h"
  COMMAND ${COMPANION_PROTOC}
  ARGS --cpp_out "${PROTO_GEN_DIR}" -I "${CMAKE_SOURCE_DIR}/proto" "${PROTO_SRC}"
  DEPENDS "${PROTO_SRC}"
  VERBATIM
)

add_executable(companiond
  main.cpp
  companion_app.cpp
  uart_bus.cpp
  can_bus.cpp
  iio_reader.cpp
  ipc_server.cpp
  mqtt_pub.cpp
  boot_slot.cpp
  "${PROTO_GEN_DIR}/telemetry.pb.cc"
)
target_include_directories(companiond PRIVATE
  "${PROTO_GEN_DIR}"
  ${CMAKE_SOURCE_DIR}/src/common
  ${CMAKE_SOURCE_DIR}/src/buses
  ${CMAKE_SOURCE_DIR}/src/sensors
  ${MOSQUITTO_INCLUDE_DIRS}
  ${Protobuf_INCLUDE_DIRS}
)
target_link_libraries(companiond PRIVATE
  c_parser
  companion_sensors
  companion_runtime
  companion_warnings
  ${MOSQUITTO_LIBRARIES}
  protobuf::libprotobuf
  pthread
)
if(SYSTEMD_FOUND)
  target_compile_definitions(companiond PRIVATE COMPANION_HAVE_SYSTEMD=1)
  target_include_directories(companiond PRIVATE ${SYSTEMD_INCLUDE_DIRS})
  target_link_libraries(companiond PRIVATE ${SYSTEMD_LIBRARIES})
endif()
