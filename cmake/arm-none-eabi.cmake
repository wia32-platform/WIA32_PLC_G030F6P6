# Toolchain file for arm-none-eabi-gcc (bare-metal, Cortex-M).
set(CMAKE_SYSTEM_NAME      Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# If the compiler is not in PATH: -DARM_TOOLCHAIN_PATH=/path/to/bin
if(DEFINED ARM_TOOLCHAIN_PATH)
    set(_tc "${ARM_TOOLCHAIN_PATH}/")
elseif(DEFINED ENV{ARM_TOOLCHAIN_PATH})
    set(_tc "$ENV{ARM_TOOLCHAIN_PATH}/")
else()
    set(_tc "")
endif()

# Fail early with a clear message instead of a cryptic "compiler not found" later
find_program(_wia_arm_gcc arm-none-eabi-gcc HINTS "${_tc}" NO_DEFAULT_PATH)
if(NOT _wia_arm_gcc)
    find_program(_wia_arm_gcc arm-none-eabi-gcc)
endif()
if(NOT _wia_arm_gcc)
    message(FATAL_ERROR "arm-none-eabi-gcc not found. Install the Arm GNU Toolchain and add it to PATH, "
                        "or pass -DARM_TOOLCHAIN_PATH=/path/to/bin")
endif()

set(CMAKE_C_COMPILER   ${_tc}arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER ${_tc}arm-none-eabi-g++)
set(CMAKE_OBJCOPY      ${_tc}arm-none-eabi-objcopy CACHE INTERNAL "")
set(CMAKE_SIZE         ${_tc}arm-none-eabi-size    CACHE INTERNAL "")

# Do not try to run/link a test program on the host
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
