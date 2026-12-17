cmake_minimum_required(VERSION 3.16)
project(k230_chess_vision LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(K230_HOST_MOCK "Build on host PC without K230 SDK for unit testing" OFF)

set(SOURCES
    src/main.cpp
    src/camera_capture.cpp
    src/ai_pipeline.cpp
    src/debug_preview.cpp
    src/uart_sender.cpp
)

add_executable(main.elf ${SOURCES})
target_include_directories(main.elf PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(K230_HOST_MOCK)
    target_compile_definitions(main.elf PRIVATE K230_HOST_MOCK=1)
    find_package(Threads REQUIRED)
    target_link_libraries(main.elf PRIVATE Threads::Threads)
else()
    if(NOT DEFINED K230_SDK_ROOT)
        set(K230_SDK_ROOT $ENV{K230_SDK_ROOT})
    endif()
    if(NOT K230_SDK_ROOT)
        message(FATAL_ERROR "Please set K230_SDK_ROOT to your 01Studio RT-Smart SDK directory!")
    endif()

    set(RTSMART_ROOT "${K230_SDK_ROOT}/src/rtsmart")
    set(NNCASE_ROOT "${RTSMART_ROOT}/libs/nncase/riscv64")
    set(MPP_ROOT "${RTSMART_ROOT}/mpp")
    set(HAL_ROOT "${RTSMART_ROOT}/libs/rtsmart_hal")
    set(K230_MPP_CONFIG_DIR "${RTSMART_ROOT}/rtsmart/kernel/bsp/maix3"
        CACHE PATH "Directory containing the SDK-generated k_autoconf_comm.h")
    set(RT_LINKER_SCRIPT "${RTSMART_ROOT}/examples/ai/face_detection/cmake/link.lds")

    if(NOT EXISTS "${K230_MPP_CONFIG_DIR}/k_autoconf_comm.h" OR NOT EXISTS "${RT_LINKER_SCRIPT}")
        message(FATAL_ERROR "Prepare the RT-Smart SDK board configuration and examples first")
    endif()

    target_include_directories(main.elf PRIVATE
        ${NNCASE_ROOT}
        ${NNCASE_ROOT}/gsl/include
        ${NNCASE_ROOT}/nncase/include
        ${NNCASE_ROOT}/nncase/include/nncase/runtime
        ${NNCASE_ROOT}/rvvlib/include
        ${MPP_ROOT}/include
        ${MPP_ROOT}/include/comm
        ${MPP_ROOT}/include/ioctl
        ${MPP_ROOT}/userapps/api
        ${K230_MPP_CONFIG_DIR}
        ${K230_SDK_ROOT}/include
        ${HAL_ROOT}/drivers/uart
        ${HAL_ROOT}/drivers/fpioa
        ${HAL_ROOT}/components/k230_syscalls
        ${HAL_ROOT}/utils
    )

    target_link_directories(main.elf PRIVATE
        ${NNCASE_ROOT}/nncase/lib
        ${NNCASE_ROOT}/rvvlib
        ${MPP_ROOT}/userapps/lib
    )

    target_compile_options(main.elf PRIVATE -O3 -Wall -mcmodel=medany -march=rv64imafdcv -mabi=lp64d -fopenmp)
    target_link_options(main.elf PRIVATE -static "LINKER:-T,${RT_LINKER_SCRIPT}")
    target_sources(main.elf PRIVATE "${MPP_ROOT}/userapps/src/connector/mpi_connector.c")
    target_sources(main.elf PRIVATE
        "${HAL_ROOT}/drivers/uart/drv_uart.c"
        "${HAL_ROOT}/drivers/fpioa/drv_fpioa.c"
        "${HAL_ROOT}/utils/hal_utils.c")
    target_compile_definitions(main.elf PRIVATE K230_RT_SMART=1)

    target_link_libraries(main.elf PRIVATE
        -Wl,--start-group
        rvv
        Nncase.Runtime.Native
        nncase.rt_modules.k230
        functional_k230
        sys
        vicap
        vb
        isp
        sensor
        atomic
        vo
        gsdma
        pthread
        m
        -Wl,--end-group
    )
endif()
