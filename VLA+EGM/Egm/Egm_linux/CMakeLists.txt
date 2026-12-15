cmake_minimum_required(VERSION 3.10)
project (one_joint_move CXX)
set(CMAKE_CXX_STANDARD 17)
set (CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/bin) # папка для выходного .exe
#set(CMAKE_PREFIX_PATH  "C:/Cpp_Projects/Protobuf_GCC_Eclipse/protobuf_installed") # путь, где искать пакет
if(WIN32)
    # На Windows используется готовый комплект Protobuf из lib/protobuf_installed.
    set(CMAKE_PREFIX_PATH ${CMAKE_CURRENT_SOURCE_DIR}/lib/protobuf_installed)
endif()
# На Linux Protobuf берётся системный (пакеты protobuf-compiler и libprotobuf-dev).
find_package(Protobuf REQUIRED)
include_directories(${Protobuf_INCLUDE_DIRS})
include_directories(${CMAKE_CURRENT_BINARY_DIR})
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS egm.proto)
file(GLOB_RECURSE sources ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_executable(
${PROJECT_NAME} ${sources}
${PROTO_SRCS} ${PROTO_HDRS}
)
target_link_libraries(${PROJECT_NAME} ${Protobuf_LIBRARIES})
target_include_directories(${PROJECT_NAME} PUBLIC ${PROJECT_SOURCE_DIR}/include)
if(WIN32)
target_link_libraries(${PROJECT_NAME} wsock32 ws2_32)
endif()

# Отдельная цель журналирования обратной связи; исходный target не изменяется.
add_executable(
    one_joint_move_feedback
    examples/main_one_joint_move_feedback.cpp
    src/udp_server.cpp
    ${PROTO_SRCS}
    ${PROTO_HDRS}
)
target_link_libraries(one_joint_move_feedback ${Protobuf_LIBRARIES})
target_include_directories(one_joint_move_feedback PUBLIC ${PROJECT_SOURCE_DIR}/include)
if(WIN32)
    target_link_libraries(one_joint_move_feedback wsock32 ws2_32)
endif()

# Offline-проверка на Linux: имитация контроллера по UDP на localhost, без RobotStudio.
if(UNIX)
    add_executable(
        loopback_test
        examples/loopback_test.cpp
        ${PROTO_SRCS}
        ${PROTO_HDRS}
    )
    target_link_libraries(loopback_test ${Protobuf_LIBRARIES})
    target_include_directories(loopback_test PUBLIC ${PROJECT_SOURCE_DIR}/include ${CMAKE_CURRENT_BINARY_DIR})
endif()

# set(CMAKE_CXX_STANDARD 11) - requaried for OpenCV
# find_package(OpenCV REQUIRED)
# target_link_libraries(${PROJECT_NAME} ${OpenCV_LIBS})
