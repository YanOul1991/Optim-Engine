# RHI module
#
# Module dependencies :
#   * core
#   * slang

add_library(rhi)

target_include_directories(rhi 
  PUBLIC 
    "${CMAKE_CURRENT_SOURCE_DIR}/Public/"
    "${CMAKE_CURRENT_SOURCE_DIR}/Public/OptimEngine/"
  PRIVATE 
    "${CMAKE_CURRENT_SOURCE_DIR}/Private/"
)

target_sources(rhi PRIVATE
  Private/RHI.cpp
  Private/Shaders.cpp
)

target_link_libraries(rhi PRIVATE 
  core
  slang::slang
)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(rhi PRIVATE -fvisibility=hidden)
endif()

export_headers(rhi)