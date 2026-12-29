cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

set(CMAKE_PROJECT_NAME STM32-EC11Test)

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

project(${CMAKE_PROJECT_NAME} LANGUAGES C ASM)
message("Build type: " ${CMAKE_BUILD_TYPE})

add_executable(${CMAKE_PROJECT_NAME})

add_subdirectory(cmake/stm32cubemx)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    BSP/Src/delay.c
    BSP/Src/i2c_stm32_ll.c
    BSP/Src/bsp_i2c.c
    BSP/Src/oled_port.c
    BSP/Src/oled.c
    BSP/Src/oled_data.c
    BSP/Src/multi_button.c
    BSP/Src/key_port.c
    BSP/Src/ec11.c
    BSP/Src/app_encoder_test.c
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    BSP/Inc
)

target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE)

# EC11 接线选择：PA6_PA7（默认，oled_encoder 接线） / PB6_PB7（LL Interrupt 接线）
set(EC11_PIN_SET "PA6_PA7" CACHE STRING "EC11 pin set: PA6_PA7 or PB6_PB7")
set_property(CACHE EC11_PIN_SET PROPERTY STRINGS PA6_PA7 PB6_PB7)
if(EC11_PIN_SET STREQUAL "PA6_PA7")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE EC11_PINS_PA6_PA7=1)
elseif(EC11_PIN_SET STREQUAL "PB6_PB7")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE EC11_PINS_PA6_PA7=0)
else()
    message(FATAL_ERROR "EC11_PIN_SET must be PA6_PA7 or PB6_PB7")
endif()
message(STATUS "EC11 pins: ${EC11_PIN_SET}")

# OLED IIC 后端：SOFT（默认，GPIO 模拟） / HARD（I2C2 400 kHz，刷新更快）
set(BSP_I2C_BACKEND "SOFT" CACHE STRING "OLED IIC backend: SOFT or HARD")
set_property(CACHE BSP_I2C_BACKEND PROPERTY STRINGS SOFT HARD)
if(BSP_I2C_BACKEND STREQUAL "HARD")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE BSP_I2C_BACKEND_SOFT=0)
    message(STATUS "IIC backend: HARD (I2C2, PB10/PB11)")
else()
    message(STATUS "IIC backend: SOFT (GPIO bit-bang, PB10/PB11)")
endif()

list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx
)
