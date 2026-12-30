message("")
message("⚙️ Configuring DAM (Hexray)")

file(GLOB CUBEMX_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/cubemx/Src/*.c")
set(CUBEMX_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${SHARED_HW_INCLUDE_DIR_CPP}"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/cubemx/Inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/boot"
)

set(JOBS_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/jobs.cpp")
set(TASKS_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/tasks.cpp")
set(SYSTEM_SRCS ${JOBS_SRC} ${TASKS_SRC})
set(SYSTEM_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/boot"
)

file(GLOB_RECURSE APP_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/app/*.cpp")
set(APP_SHARED_SRCS
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_bootcount.cpp"
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_timer.cpp"
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_crc32.cpp"
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_crc8.cpp"
)
set(APP_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/app"
        "${SHARED_APP_INCLUDE_DIR}" "${SHARED_APP_INCLUDE_DIR_CPP}"
)

file(GLOB_RECURSE IO_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/io/*.cpp")
set(IO_SHARED_SRCS
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_time.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_filesystem.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_canLogging.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_shdnLoopNode.cpp"
)
set(IO_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/io"
        "${SHARED_IO_INCLUDE_DIR}" "${SHARED_IO_INCLUDE_DIR_CPP}"
)

file(GLOB_RECURSE HW_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/hw/*.cpp")
set(HW_SHARED_SRCS
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_crc.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_error.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_sd.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_usb.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_can_hx.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_uart.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_hardFaultHandler.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_mpu.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_pwmOutput.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_resetReason.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_bootup.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_runTimeStat.cpp"

)
set(HW_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/hw"
        "${SHARED_HW_INCLUDE_DIR}" "${SHARED_HW_INCLUDE_DIR_CPP}"
)
# chimera sources
set(CHIMERA_SRCS
        ${HW_SRCS}
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_error.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_sd.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_usb.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_can_hx.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_uart.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_hardFaultHandler.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_mpu.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_pwmOutput.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/chimera.cpp"
)
set(CHIMERA_INCLUDE_DIRS ${HW_INCLUDE_DIRS} ${IO_INCLUDE_DIRS})

if ("${TARGET}" STREQUAL "binary")
    set(ARM_CORE "cm33")
    if ("${BOOTLOAD}" STREQUAL "ON")
        set(LINKER_SCRIPT "${LINKER_DIR}/stm32h562ritx/stm32h562ritx_app.ld")
    else ()
        set(LINKER_SCRIPT "${LINKER_DIR}/stm32h562ritx/stm32h562ritx_app_only.ld")
    endif ()
    set(SRCS ${APP_SRCS} ${APP_SHARED_SRCS} ${IO_SRCS} ${IO_SHARED_SRCS} ${HW_SRCS} ${HW_SHARED_SRCS} ${SYSTEM_SRCS})
    set(INCLUDE_DIRS ${APP_INCLUDE_DIRS} ${IO_INCLUDE_DIRS} ${HW_INCLUDE_DIRS} ${SHARED_UTIL_INCLUDE_DIR} ${SYSTEM_INCLUDE_DIRS} ${CUBEMX_INCLUDE_DIRS})

    embedded_binary(
            "hexray_DAM_app"
            "${SRCS}"
            "${INCLUDE_DIRS}"
            "${LINKER_SCRIPT}"
            "${ARM_CORE}"
    )

    set(STM32_HAL_SRCS
            "stm32h5xx_hal.c"
            "stm32h5xx_hal_rcc.c"
            "stm32h5xx_hal_rcc_ex.c"
            "stm32h5xx_hal_pwr.c"
            "stm32h5xx_hal_pwr_ex.c"
            "stm32h5xx_hal_cortex.c"
            "stm32h5xx_hal_exti.c"
            "stm32h5xx_hal_tim.c"
            "stm32h5xx_hal_tim_ex.c"
            "stm32h5xx_hal_uart.c"
            "stm32h5xx_hal_uart_ex.c"
            "stm32h5xx_hal_rtc.c"
            "stm32h5xx_hal_gpio.c"
            "stm32h5xx_hal_icache.c"
            "stm32h5xx_hal_fdcan.c"
            "stm32h5xx_hal_pcd.c"
            "stm32h5xx_hal_sd.c"
            "stm32h5xx_hal_crc.c"
            "stm32h5xx_ll_sdmmc.c"
            "stm32h5xx_ll_usb.c"
            "stm32h5xx_hal_pcd_ex.c"
            "stm32h5xx_hal_crc_ex.c"
            "stm32h5xx_hal_rtc_ex.c"
            "stm32h5xx_hal_iwdg.c"
            "stm32h5xx_hal_dma.c"
            "stm32h5xx_hal_dma_ex.c"
    )
    set(CUBEMX_INCLUDE_DIRS_ ${CUBEMX_INCLUDE_DIRS} ${SYSTEM_INCLUDE_DIRS})
    stm32h562xx_cube_library(
            "hexray_DAM_stm32"
            "${STM32_HAL_SRCS}"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/cubemx/DAM.ioc"
            "${CUBEMX_SRCS}"
            "${CUBEMX_INCLUDE_DIRS_}"
            TRUE
            "${ARM_CORE}"
    )

    # JSONCAN
    jsoncan_embedded_library_cpp(DAM hexray "${CMAKE_CURRENT_BINARY_DIR}" ${ARM_CORE})

    # CommitInfo
    commit_info_library(
            "hexray_DAM_app.elf"
            "hexray_DAM_commit_info"
            "${CMAKE_CURRENT_BINARY_DIR}/app"
    )

    target_link_libraries("hexray_DAM_app.elf" PRIVATE "hexray_DAM_stm32" "hexray_DAM_commit_info" "hexray_DAM_jsoncan" "m" "logfs_cm7")
    target_compile_definitions("hexray_DAM_app.elf" PRIVATE DAM)

    add_chimera_stm32h5("hexray_DAM_chimera" "${CHIMERA_SRCS}" "${CHIMERA_INCLUDE_DIRS}" "hexray_chimera_v2_proto_cm33")
    target_link_libraries("hexray_DAM_chimera.elf" PRIVATE "hexray_DAM_stm32")

    if ("${BOOTLOAD}" STREQUAL "ON")
        target_compile_definitions("hexray_DAM_app.elf" PRIVATE BOOTLOAD)

        file(GLOB BOOT_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/boot/*.cpp")
        file(GLOB BOOT_CUBEMX_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/boot/cubemx/Src/*.c")
        set(BOOT_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/boot" "${CMAKE_CURRENT_SOURCE_DIR}/boot/cubemx/Inc")
        no_checks("${CMAKE_CURRENT_SOURCE_DIR}/boot/cubemx/Src/syscalls.c")
        stm32h5_boot_binary(
                "hexray_DAM_boot"
                "${BOOT_SRCS}"
                "${BOOT_CUBEMX_SRCS}"
                "${BOOT_INCLUDE_DIRS}"
                "hexray_DAM"
                "${CMAKE_CURRENT_SOURCE_DIR}/boot/cubemx/DAM_boot.ioc"
        )
        target_link_libraries("hexray_DAM_boot.elf" PRIVATE "hexray_DAM_commit_info")
        embedded_image(
                "hexray_DAM"
                "hexray_DAM_app.hex"
                "${CMAKE_CURRENT_BINARY_DIR}/hexray_DAM_app.hex"
                "hexray_DAM_boot.hex"
                "${CMAKE_CURRENT_BINARY_DIR}/hexray_DAM_boot.hex"
        )
    endif ()

elseif ("${TARGET}" STREQUAL "test")
    file(GLOB_RECURSE TEST_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test/*.cpp")
    set(FAKE_SRCS
            "${SHARED_FAKES_DIR_CPP}/io_time.cpp"
    )
    set(IO_TEST_SRCS
            "${CMAKE_CURRENT_SOURCE_DIR}/src/io/io_telemMessage.cpp"
    )
    set(SRCS ${APP_SRCS} ${APP_SHARED_SRCS} ${TEST_SRCS} ${FAKE_SRCS} ${IO_TEST_SRCS})
    set(INCLUDE_DIRS
            ${APP_INCLUDE_DIRS} ${IO_INCLUDE_DIRS} ${HW_INCLUDE_DIRS}
            ${SHARED_FAKES_DIR_CPP} ${SYSTEM_INCLUDE_DIRS}
            ${SHARED_UTIL_INCLUDE_DIR_CPP} ${CUBEMX_INCLUDE_DIRS}
    )
    compile_gtest_executable(
            "hexray_DAM_test"
            "${SRCS}"
            "${INCLUDE_DIRS}"
    )

    add_compile_definitions("hexray_DAM_test" PRIVATE STM32H562Rx)

    # JSONCAN
    jsoncan_library_cpp(DAM hexray "${CMAKE_CURRENT_BINARY_DIR}")

    # CommitInfo
    commit_info_library(
            "hexray_DAM_test"
            "hexray_DAM_commit_info"
            "${CMAKE_CURRENT_BINARY_DIR}/app"
    )

    target_link_libraries("hexray_DAM_test" PRIVATE "hexray_DAM_commit_info" "hexray_DAM_jsoncan")
    target_compile_definitions("hexray_DAM_test" PRIVATE STM32H562xx)
endif ()