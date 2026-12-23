cmake_minimum_required(VERSION 3.22)

# The toolchain file is picked up automatically unless one is given explicitly
if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/cmake/arm-none-eabi.cmake")
endif()

project(WIA32G030 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)          # -std=gnu11
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# ---- MCU parameters ---------------------------------------------------------
set(MCU_FLAGS -mcpu=cortex-m0plus -mthumb -mfloat-abi=soft)
set(LINKER_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/Platform/STM32G030F6P6/STM32G030F6PX_FLASH.ld")

# Link-time optimization for the size builds (Release, MinSizeRel): about 1.3 KB less Flash. Debug never uses it.
# Turn off with -DWIA_LTO=OFF if a problem has to be narrowed down.
option(WIA_LTO "Link-time optimization in Release/MinSizeRel" ON)

# Float VM instructions (ADDFI, SUBFI, MOVFR, JGREF, JGEQF, JLEQF): they pull in the soft-float library (about 4 KB of Flash).
# OFF: an image that contains one is rejected / the instruction ends in MODEERROR. See README.md.
option(WIA_FLOAT_SUPPORT "Implement the float VM instructions" OFF)

if(WIA_FLOAT_SUPPORT)
    message(WARNING "WIA_FLOAT_SUPPORT=ON needs about 20.6 KB of Flash for the firmware, but the default layout gives it 20 KB "
                    "(12 KB are reserved for the VM image). Give the firmware one more page: FLASH_IMG_START_ADDRESS 0x08005800, "
                    "FLASH_IMG_PAGE_COUNT 5 (vm_port_cfg.h) and LENGTH = 22K (STM32G030F6PX_FLASH.ld).")
endif()

option(WIA_WERROR "Treat compiler warnings as errors" OFF)

# ---- Sources ----------------------------------------------------------------
file(GLOB VM_SRC    CONFIGURE_DEPENDS VM/src/*.c)
file(GLOB PLAT_SRC  CONFIGURE_DEPENDS Platform/STM32G030F6P6/*.c)
file(GLOB CORE_SRC  CONFIGURE_DEPENDS Core/Src/*.c)

add_executable(${PROJECT_NAME}.elf
    ${CORE_SRC}
    ${VM_SRC}
    ${PLAT_SRC}
)

target_include_directories(${PROJECT_NAME}.elf PRIVATE
    Core/Inc
    Drivers/CMSIS/Device/ST/STM32G0xx/Include
    Drivers/CMSIS/Include
    VM/inc
    VM/port
    Platform/STM32G030F6P6
)

target_compile_definitions(${PROJECT_NAME}.elf PRIVATE
    STM32G030xx                 # CMSIS device header only: the firmware has no HAL/LL driver
    $<$<BOOL:${WIA_FLOAT_SUPPORT}>:VM_FLOAT_SUPPORT=1>
    $<$<CONFIG:Debug>:DEBUG>
    $<$<CONFIG:Debug>:WIA_CRC_SELFTEST>   # Debug: HW_CRC_Init() checks the CRC unit against the known value 0x4B37
)

target_compile_options(${PROJECT_NAME}.elf PRIVATE
    ${MCU_FLAGS}
    -ffunction-sections -fdata-sections
    -Wall -Wextra -Wno-unused-parameter
    $<$<BOOL:${WIA_WERROR}>:-Werror>
    -fstack-usage
    $<$<CONFIG:Debug>:-Os -g3>
    $<$<CONFIG:Release>:-Os>
    $<$<CONFIG:RelWithDebInfo>:-Os -g>
    $<$<CONFIG:MinSizeRel>:-Os>
    $<$<AND:$<BOOL:${WIA_LTO}>,$<OR:$<CONFIG:Release>,$<CONFIG:MinSizeRel>>>:-flto>
)

target_link_options(${PROJECT_NAME}.elf PRIVATE
    ${MCU_FLAGS}
    -T${LINKER_SCRIPT}
    -nostartfiles               # own startup file, no crt0/crti/crtbegin and no __libc_init_array (C only)
    --specs=nano.specs          # newlib-nano; NO nosys: a stray malloc/printf/_write is a link error, not 4 KB of Flash
    -Wl,-Map=${PROJECT_NAME}.map,--cref
    -Wl,--gc-sections
    -Wl,--print-memory-usage
    -static
    $<$<AND:$<BOOL:${WIA_LTO}>,$<OR:$<CONFIG:Release>,$<CONFIG:MinSizeRel>>>:-flto -Os>
)
target_link_libraries(${PROJECT_NAME}.elf PRIVATE c m gcc)
set_target_properties(${PROJECT_NAME}.elf PROPERTIES LINK_DEPENDS ${LINKER_SCRIPT})

# ---- .hex / .bin + size -----------------------------------------------------
add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}.elf>
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${PROJECT_NAME}.elf> ${PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${PROJECT_NAME}.elf> ${PROJECT_NAME}.bin
)
