cmake_minimum_required(VERSION 3.10)

# 设置交叉编译
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
# 这里指定的路径必须是绝对路径 "参考交叉开发，交叉编译器安装"
#set(CMAKE_C_COMPILER /usr/local/arm/5.4.0/usr/bin/arm-linux-gcc)
#set(CMAKE_CXX_COMPILER /usr/local/arm/5.4.0/usr/bin/arm-linux-g++)

# 这里指定的rk3568交叉编译器路径，必须是绝对路径
set(CMAKE_C_COMPILER /usr/local/gcc-linaro-7.5.0-2019.12-x86_64_aarch64-linux-gnu/bin//aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER /usr/local/gcc-linaro-7.5.0-2019.12-x86_64_aarch64-linux-gnu/bin//aarch64-linux-gnu-g++)

project(lvgl)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -O2 -DNDEBUG -pthread -ffunction-sections -fdata-sections")
set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -Wl,--gc-sections")

set(CMAKE_C_STANDARD 99)#C99 # lvgl officially support C99 and above
set(CMAKE_CXX_STANDARD 17)#C17
set(CMAKE_CXX_STANDARD_REQUIRED ON)


set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)

add_subdirectory(lvgl)
target_include_directories(lvgl PUBLIC ${PROJECT_SOURCE_DIR})

# ==================== 模块头文件路径 ====================
include_directories(
    ${PROJECT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/lvgl
    ${PROJECT_SOURCE_DIR}/modules
    ${PROJECT_SOURCE_DIR}/modules/security
    ${PROJECT_SOURCE_DIR}/modules/security/camera
    ${PROJECT_SOURCE_DIR}/modules/security/detect
    ${PROJECT_SOURCE_DIR}/modules/security/image
    ${PROJECT_SOURCE_DIR}/modules/security/sensor
    ${PROJECT_SOURCE_DIR}/modules/security/thread
    ${PROJECT_SOURCE_DIR}/modules/security/ui
    ${PROJECT_SOURCE_DIR}/modules/security/font
    ${PROJECT_SOURCE_DIR}/modules/pir
)

add_executable(main
    main.c
    smart_home_font_18.c
    smart_home_font_22.c
    mouse_cursor_icon.c
    my_code/serial.c
    my_code/client.c
    my_code/device.c
    my_code/audio.c
    my_code/config_store.c
    my_code/tts.c
    # ===== 整合层 =====
    modules/integration.c
    # ===== PIR 人体红外检测 =====
    modules/pir/pir_sensor.c
    # ===== 智能安保系统 =====
    modules/security/ui/ui_main.c
    modules/security/ui/ui_widget.c
    modules/security/ui/ui_camera.c
    modules/security/ui/ui_album.c
    modules/security/camera/v4l2_camera.c
    modules/security/camera/camera_lvgl.c
    modules/security/thread/camera_thread.c
    modules/security/image/image.c
    modules/security/detect/detect.cc
    modules/security/detect/postprocess.cc
)

# 注释掉这行，如果要使用DRM驱动，则需要放开这行
# include(${CMAKE_CURRENT_LIST_DIR}/lvgl/tests/FindLibDRM.cmake)
# include_directories(${Libdrm_INCLUDE_DIRS})

# 注释掉下面三个，这个是在PC端使用的
# find_package(SDL2)
# find_package(SDL2_image)
# include_directories(${SDL2_INCLUDE_DIRS} ${SDL2_IMAGE_INCLUDE_DIRS})

target_link_libraries(main
    lvgl
    lvgl::examples
    lvgl::demos
    lvgl::thorvg
    m
    pthread
    ${PROJECT_SOURCE_DIR}/lib/librknnrt.so
)
add_custom_target (run COMMAND ${EXECUTABLE_OUTPUT_PATH}/main DEPENDS main)
