# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(PicoLibs C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1


set(MY_LIBRARIES
        CC1101
        TCPCC1101
        AckCC1101
        SerialIn
        UniqueID
        HighFlash
        Logger
        LedControl
        MultiCore
        BMI270
        NEO6
        E01C2G4M27D
        HighSPI
        HighI2C
        DShot600
        ADS1115
        ESC
        WS2812
        HighPIO
        PID
        ST7789
        Button
)

foreach(LIB_NAME IN LISTS MY_LIBRARIES)
    add_subdirectory(${LIB_NAME})
endforeach()


add_executable(${PROJECT_NAME}
        Main.cpp )

pico_set_program_name(${PROJECT_NAME} "PicoLibs")
pico_set_program_version(${PROJECT_NAME} "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(${PROJECT_NAME} 0)
pico_enable_stdio_usb(${PROJECT_NAME} 1)

# Add the standard include files to the build
target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
)

# Add any user requested libraries
target_link_libraries(${PROJECT_NAME} PRIVATE 
        ${MY_LIBRARIES}
        pico_stdlib
        pico_multicore
        hardware_spi
        hardware_i2c
        hardware_interp        
        hardware_pio
        hardware_dma
        pico_rand
        )

pico_add_extra_outputs(${PROJECT_NAME})
