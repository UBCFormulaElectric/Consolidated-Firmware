message("")
message("⚙️ Configuring VC (Hexray)")

file(GLOB CUBEMX_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/cubemx/Src/*.c")
set(CUBEMX_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/cubemx/Inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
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
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_pid.cpp"        
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_timer.cpp"
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_stateMachine.cpp"
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_math.cpp"
        "${SHARED_APP_INCLUDE_DIR_CPP}/app_imuReorient.cpp"
)
set(APP_INCLUDE_DIRS
        "${SHARED_APP_INCLUDE_DIR}" "${SHARED_APP_INCLUDE_DIR_CPP}" "${CMAKE_CURRENT_SOURCE_DIR}/src/app/"
)

file(GLOB_RECURSE IO_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/io/*.cpp")
set(IO_SHARED_SRCS
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_imu.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/efuse/io_efuse_TI_TPS28.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/efuse/io_efuse_TI_TPS25.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/util/"
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_time.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_shdnLoopNode.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_pump.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_semaphore.cpp"
)
set(IO_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/io"
        "${SHARED_IO_INCLUDE_DIR}" "${SHARED_IO_INCLUDE_DIR_CPP}"
        "${SHARED_IO_INCLUDE_DIR_CPP}/efuse"
)

file(GLOB_RECURSE HW_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/hw/*.cpp")
set(HW_SHARED_SRCS
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_error.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_adc.hpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_i2c.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_uart.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_spi.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_usb.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_can_hx.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_pwmOutput.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_hardFaultHandler.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_bootup.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_resetReason.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_fmac.cpp"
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
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_adc.hpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_i2c.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_uart.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_spi.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_usb.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_can_hx.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_pwmOutput.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_hardFaultHandler.cpp"
        "${SHARED_HW_INCLUDE_DIR_CPP}/hw_fmac.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/chimera.cpp"
        "${SHARED_IO_INCLUDE_DIR_CPP}/io_time.cpp"
)
set(CHIMERA_INCLUDE_DIRS
        ${HW_INCLUDE_DIRS}
        "${CMAKE_CURRENT_SOURCE_DIR}/src/hw"
)

if ("${TARGET}" STREQUAL "binary")
    if ("${BOOTLOAD}" STREQUAL "ON")
        set(LINKER_SCRIPT "${LINKER_DIR}/stm32h733vgtx/stm32h733vgtx_app.ld")
    else ()
        set(LINKER_SCRIPT "${LINKER_DIR}/stm32h733vgtx/stm32h733vgtx_app_only.ld")
    endif ()

    set(ARM_CORE "cm7")
    set(SRCS ${APP_SRCS} ${APP_SHARED_SRCS} ${IO_SRCS} ${IO_SHARED_SRCS} ${HW_SRCS} ${HW_SHARED_SRCS} ${SYSTEM_SRCS})
    set(INCLUDE_DIRS ${APP_INCLUDE_DIRS} ${IO_INCLUDE_DIRS} ${HW_INCLUDE_DIRS} ${SHARED_UTIL_INCLUDE_DIR} ${SYSTEM_INCLUDE_DIRS} ${CUBEMX_INCLUDE_DIRS})

    embedded_binary(
            "hexray_VC_app"
            "${SRCS}"
            "${INCLUDE_DIRS}"
            "${LINKER_SCRIPT}"
            "${ARM_CORE}"
    )

    # Controls at -O2 (also in Debug): -Os/-O0 keep the Eigen, dual number and CORDIC code in calls, and the optimizer
    # then does not fit the 100 Hz loop. Source options come after the target's -Os/-O0, so -O2 wins.
    file(GLOB_RECURSE CONTROLS_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/app/controls/*.cpp")
    set_source_files_properties(${CONTROLS_SRCS} PROPERTIES COMPILE_OPTIONS -O2)

    set(STM32_HAL_SRCS
            "stm32h7xx_hal_adc_ex.c"
            "stm32h7xx_hal_adc.c"
            "stm32h7xx_hal.c"
            "stm32h7xx_hal_rcc.c"
            "stm32h7xx_hal_rcc_ex.c"
            "stm32h7xx_hal_pwr_ex.c"
            "stm32h7xx_hal_cortex.c"
            "stm32h7xx_hal_fmac.c"
            "stm32h7xx_hal_cordic.c"
            "stm32h7xx_hal_dma_ex.c"
            "stm32h7xx_hal_dma.c"
            "stm32h7xx_hal_exti.c"
            "stm32h7xx_hal_fdcan.c"
            "stm32h7xx_hal_gpio.c"
            "stm32h7xx_hal_i2c.c"
            "stm32h7xx_hal_i2c_ex.c"
            "stm32h7xx_hal_pcd.c"
            "stm32h7xx_hal_pcd_ex.c"
            "stm32h7xx_hal_spi.c"
            "stm32h7xx_hal_tim.c"
            "stm32h7xx_hal_tim_ex.c"
            "stm32h7xx_hal_uart.c"
            "stm32h7xx_hal_uart_ex.c"
            "stm32h7xx_ll_usb.c"
            "stm32h7xx_hal_spi.c"
            "stm32h7xx_hal_tim_ex.c"
            "stm32h7xx_hal_gpio.c"
            "stm32h7xx_hal_iwdg.c"
    )
    stm32h733xx_cube_library(
            "hexray_VC_stm32"
            "${STM32_HAL_SRCS}"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/cubemx/VC.ioc"
            "${CUBEMX_SRCS}"
            "${CUBEMX_INCLUDE_DIRS}"
            TRUE
            "${ARM_CORE}"
    )

    # JSONCAN
    jsoncan_embedded_library_cpp(VC hexray "${CMAKE_CURRENT_BINARY_DIR}" ${ARM_CORE})

    # CommitInfo
    commit_info_library(
            "hexray_VC_app.elf"
            "hexray_VC_commit_info"
            "${CMAKE_CURRENT_BINARY_DIR}/app"
    )

    target_link_libraries("hexray_VC_app.elf" PRIVATE "hexray_VC_stm32" "hexray_VC_commit_info" "hexray_VC_jsoncan" "m" "autodiff_interface" "sbg_ecom_${ARM_CORE}")
    target_compile_definitions("hexray_VC_app.elf" PRIVATE VC)

    if ("${BOOTLOAD}" STREQUAL "ON")
        target_compile_definitions("hexray_VC_app.elf" PRIVATE BOOTLOAD)

        # Bootloader files.
        file(GLOB BOOT_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/boot/*.cpp")
        file(GLOB BOOT_CUBEMX_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/boot/cubemx/Src/*.c")
        set(BOOT_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/boot" "${CMAKE_CURRENT_SOURCE_DIR}/boot/cubemx/Inc")
        no_checks("${CMAKE_CURRENT_SOURCE_DIR}/boot/cubemx/Src/syscalls.c")
        # Creates the hex file for the bootloader
        stm32h7_boot_binary(
                "hexray_VC_boot"
                "${BOOT_SRCS}"
                "${BOOT_CUBEMX_SRCS}"
                "${BOOT_INCLUDE_DIRS}"
                "vc"
                "${CMAKE_CURRENT_SOURCE_DIR}/boot/cubemx/vc_boot.ioc"
        )
        target_link_libraries("hexray_VC_boot.elf" PRIVATE "hexray_VC_commit_info")
        # Creating the combined result of the boot and the app
        embedded_image(
                "hexray_VC"
                "hexray_VC_app.hex"
                "${CMAKE_CURRENT_BINARY_DIR}/hexray_VC_app.hex"
                "hexray_VC_boot.hex"
                "${CMAKE_CURRENT_BINARY_DIR}/hexray_VC_boot.hex"
        )
    endif ()

    add_chimera_stm32h7("hexray_VC_chimera" "${CHIMERA_SRCS}" "${CHIMERA_INCLUDE_DIRS}" "hexray_chimera_v2_proto_cm7")
    target_link_libraries("hexray_VC_chimera.elf" PRIVATE "hexray_VC_stm32")
elseif ("${TARGET}" STREQUAL "test")
    file(GLOB_RECURSE TEST_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test/*.cpp")
    set(SRCS ${APP_SRCS} ${APP_SHARED_SRCS} ${JOBS_SRC} ${TEST_SRCS}
            "${SHARED_FAKES_DIR_CPP}/io_imu.cpp"
            "${SHARED_FAKES_DIR_CPP}/io_time.cpp"
            "${SHARED_FAKES_DIR_CPP}/io_pumpController.cpp"
            "${SHARED_FAKES_DIR_CPP}/io_shdnLoopNode.cpp"
            "${SHARED_FAKES_DIR_CPP}/io_semaphore.cpp"
    )
    set(INCLUDE_DIRS
            "${CMAKE_CURRENT_SOURCE_DIR}/test"
            ${APP_INCLUDE_DIRS} ${SHARED_FAKES_DIR_CPP} ${IO_INCLUDE_DIRS} ${TEST_INCLUDE_DIRS}
            ${SYSTEM_INCLUDE_DIRS} ${SHARED_UTIL_INCLUDE_DIR_CPP}
    )
    compile_gtest_executable(
            "hexray_VC_test"
            "${SRCS}"
            "${INCLUDE_DIRS}"
    )

    add_compile_definitions("hexray_VC_test" PRIVATE STM32h763Rx)

    # JSONCAN
    jsoncan_library_cpp(VC hexray "${CMAKE_CURRENT_BINARY_DIR}")

    # CommitInfo
    commit_info_library(
            "hexray_VC_test"
            "hexray_VC_commit_info"
            "${CMAKE_CURRENT_BINARY_DIR}/app"
    )

    target_link_libraries("hexray_VC_test" PRIVATE "hexray_VC_commit_info" "hexray_VC_jsoncan" "autodiff_interface")
    target_compile_definitions("hexray_VC_test" PRIVATE STM32H733xx)

    # Controls MATLAB Simulation
    file(GLOB_RECURSE TV_SRCS CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/controls/*.cpp"
            "${SHARED_APP_INCLUDE_DIR_CPP}/app_pid.cpp"
    )
    
    # SIMULINK SHARED LIBRARY: cmake --build build_fw_test --target tv_controls_sim
    set(TV_SIM_OUTPUT_DIR "${CMAKE_BINARY_DIR}/controls_sim")
    add_library("tv_controls_sim" SHARED EXCLUDE_FROM_ALL ${TV_SRCS})
    set_target_properties("tv_controls_sim" PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${TV_SIM_OUTPUT_DIR}"
            LIBRARY_OUTPUT_DIRECTORY "${TV_SIM_OUTPUT_DIR}"
            ARCHIVE_OUTPUT_DIRECTORY "${TV_SIM_OUTPUT_DIR}"
            # Windows: tv_controls_sim.dll with the import library tv_controls_sim.lib
            PREFIX ""
            IMPORT_PREFIX ""
            IMPORT_SUFFIX ".lib"
            # macOS: record the absolute path as the install name, so the MEX file finds the .dylib without an rpath
            INSTALL_NAME_DIR "${TV_SIM_OUTPUT_DIR}"
            BUILD_WITH_INSTALL_NAME_DIR ON)
    
    # Put it all together
    target_include_directories("tv_controls_sim" PRIVATE "${INCLUDE_DIRS}" "${TV_CAN_INCLUDE_DIR}")
    target_link_libraries("tv_controls_sim" PRIVATE "autodiff_interface" "eigen_interface" "m")
    add_dependencies("tv_controls_sim" "hexray_VC_can_utils_header")
    target_compile_options("tv_controls_sim" PRIVATE -O2)
    target_compile_definitions("tv_controls_sim" PRIVATE EIGEN_NO_DEBUG)
    
    if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        if (WIN32)
            # Link libgcc, libstdc++ and winpthread into the DLL, so it does not need the MinGW DLLs on the PATH
            target_link_options("tv_controls_sim" PRIVATE -static)
        else ()
            target_link_options("tv_controls_sim" PRIVATE -static-libgcc -static-libstdc++)
        endif ()
    endif ()


    # MATLAB STATIC LIBRARY
    set(TV_ARCHIVE_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}")
    set(TV_CAN_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/app")
    add_custom_target("hexray_VC_can_utils_header" DEPENDS "${TV_CAN_INCLUDE_DIR}/app_canUtils.hpp")


    # MATPLOTLIB TESTING (only when matplotlib-cpp could be configured, see cmake/matplotlib.cmake)
    if (TARGET matplotlib_cpp)
        add_executable(test_controls)
        target_sources(test_controls PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}/plot_tests.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/src/app/controls/estimation/tire_model.cpp"
                "${CMAKE_CURRENT_SOURCE_DIR}/src/app/controls/allocation/optimizer.cpp"
        )
        target_include_directories(test_controls PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}/src/app"
                ${SHARED_UTIL_INCLUDE_DIR_CPP}
                ${SHARED_IO_INCLUDE_DIR_CPP}
        )
        target_link_libraries(test_controls PRIVATE "matplotlib_cpp" "autodiff_interface")
        target_compile_options(test_controls PRIVATE /Zi /bigobj)
        target_link_options(test_controls PRIVATE /DEBUG /INCREMENTAL:NO)
    endif ()
    
    target_link_libraries("hexray_VC_test" PRIVATE "hexray_VC_commit_info" "hexray_VC_jsoncan" "m")
    target_compile_definitions("hexray_VC_test" PRIVATE STM32H733xx)

endif ()
