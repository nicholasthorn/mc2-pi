add_definitions(-DUSE_ASSEMBLER_CODE=0)
add_definitions(-DLINUX_BUILD)


set(TEXT_TOOL_SOURCES "main.cpp")

include_directories(${CMAKE_PREFIX_PATH}/include)
add_executable(text_tool ${TEXT_TOOL_SOURCES})
target_link_libraries(text_tool gameos windows ${SDL3_LIBRARIES} SDL3_ttf::SDL3_ttf ${ADDITIONAL_LIBS} ${MC2_GL_LIBS})
