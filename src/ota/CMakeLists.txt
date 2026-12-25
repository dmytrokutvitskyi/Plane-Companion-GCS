find_package(OpenSSL REQUIRED)

add_executable(otad
  main.cpp
  slot_manager.cpp
  verifier.cpp
)
target_include_directories(otad PRIVATE
  ${CMAKE_SOURCE_DIR}/src/daemon
  ${CMAKE_SOURCE_DIR}/src/common
)
target_link_libraries(otad PRIVATE companion_runtime companion_warnings OpenSSL::Crypto)
