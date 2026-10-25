cmake_minimum_required(VERSION 4.3)
project(LoneMS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

include(FetchContent)
FetchContent_Declare(
    asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG asio-1-36-0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(asio)

add_library(asio INTERFACE)
target_include_directories(asio SYSTEM INTERFACE ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(asio INTERFACE ASIO_STANDALONE ASIO_NO_DEPRECATED)
if (WIN32)
    target_compile_definitions(asio INTERFACE _WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(asio INTERFACE ws2_32 mswsock)
endif ()

add_library(lonems_core OBJECT
    src/net/handlers/alive_handler.cc
    src/net/handlers/login_handler.cc
    src/net/client_socket.cc
    src/net/crypto.cc
    src/net/io_context_pool.cc
    src/net/packets/login_packet.cc
    src/server/channel_server.cc
    src/server/login_server.cc
    src/server/shop_server.cc
    src/util/buffer_pool.cc
    src/util/log.cc
)
target_include_directories(lonems_core PUBLIC include)
target_link_libraries(lonems_core PUBLIC asio)
target_compile_options(lonems_core PUBLIC
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

add_executable(LoneMS src/main.cc)
target_link_libraries(LoneMS PRIVATE lonems_core)

add_executable(LoneMSHandshakeE2E e2e/handshake_e2e.cc)
target_link_libraries(LoneMSHandshakeE2E PRIVATE lonems_core)

add_executable(LoneMSSocketE2E e2e/socket_e2e.cc)
target_link_libraries(LoneMSSocketE2E PRIVATE lonems_core)

if (MINGW)
    get_filename_component(MINGW_BIN_DIR ${CMAKE_CXX_COMPILER} DIRECTORY)
    file(GLOB MINGW_RUNTIME_DLLS
        ${MINGW_BIN_DIR}/libstdc++-6.dll
        ${MINGW_BIN_DIR}/libgcc_s_seh-1.dll
        ${MINGW_BIN_DIR}/libwinpthread-1.dll
    )
    add_custom_command(TARGET LoneMS POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MINGW_RUNTIME_DLLS} $<TARGET_FILE_DIR:LoneMS>
    )
endif ()
