# SPDX-License-Identifier: MIT
# Copyright (c) 2020-2026 RVX Project Contributors

set(RVX_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/include")
set(RVX_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/source")

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  message(FATAL_ERROR "RVX requires a CMake toolchain file.\n"
    "The toolchain file configures the RISC-V toolchain for cross-compilation for RVX.\n"
    "Please clean the build directory and call CMake again with "
    "-DCMAKE_TOOLCHAIN_FILE=<sdk-path>/RVXToolchain.cmake")
endif()

if(NOT DEFINED RVX_ARCH)
  if(DEFINED RVX_ENABLE_E_EXTENSION AND RVX_ENABLE_E_EXTENSION)
    set(RVX_ARCH_EXTENSIONS "e")
  else()
    set(RVX_ARCH_EXTENSIONS "i")
  endif()
  set(RVX_ARCH_ZMMUL_SUFFIX "")
  if(DEFINED RVX_ENABLE_M_EXTENSION AND RVX_ENABLE_M_EXTENSION)
    string(APPEND RVX_ARCH_EXTENSIONS "m")
  elseif(DEFINED RVX_ENABLE_ZMMUL_EXTENSION AND RVX_ENABLE_ZMMUL_EXTENSION)
    set(RVX_ARCH_ZMMUL_SUFFIX "_zmmul")
  endif()
  if(DEFINED RVX_ENABLE_C_EXTENSION AND RVX_ENABLE_C_EXTENSION)
    string(APPEND RVX_ARCH_EXTENSIONS "c")
  endif()
  set(RVX_ARCH "rv32${RVX_ARCH_EXTENSIONS}_zicsr${RVX_ARCH_ZMMUL_SUFFIX}")
  message(STATUS "Selected RISC-V architecture for RVX: ${RVX_ARCH}")
endif()

if(RVX_ARCH MATCHES "^rv32e")
  set(RVX_ABI "ilp32e")
else()
  set(RVX_ABI "ilp32")
endif()

if(NOT DEFINED RVX_RAM_SIZE_IN_BYTES)
  set(RVX_RAM_SIZE_IN_BYTES 8192)
  message(STATUS "Using RVX_RAM_SIZE_IN_BYTES: ${RVX_RAM_SIZE_IN_BYTES} bytes (default)")
else()
  message(STATUS "Using RVX_RAM_SIZE_IN_BYTES: ${RVX_RAM_SIZE_IN_BYTES} bytes")
endif()

if(NOT DEFINED RVX_MIN_FREE_SPACE_IN_BYTES)
  set(RVX_MIN_FREE_SPACE_IN_BYTES 2048)
  message(STATUS "Using RVX_MIN_FREE_SPACE_IN_BYTES: ${RVX_MIN_FREE_SPACE_IN_BYTES} bytes (default)")
else()
  message(STATUS "Using RVX_MIN_FREE_SPACE_IN_BYTES: ${RVX_MIN_FREE_SPACE_IN_BYTES} bytes")
endif()

# Keep repeated package discovery from redefining the target or duplicating settings.
if(TARGET rvx_sdk)
  return()
endif()

add_library(rvx_sdk INTERFACE IMPORTED GLOBAL)

target_include_directories(rvx_sdk INTERFACE "${RVX_INCLUDE_DIR}")

target_compile_options(rvx_sdk INTERFACE
  -Wall
  -Wextra
  -Wpedantic
  -mstrict-align
  -ffreestanding
  -fno-builtin
  -ffunction-sections
  -fdata-sections
  "-mabi=${RVX_ABI}"
  -mno-relax
  "-march=${RVX_ARCH}"
)

target_link_options(rvx_sdk INTERFACE
  -Wl,--gc-sections
  -mstrict-align
  "-mabi=${RVX_ABI}"
  -Wl,--no-warn-rwx-segments
  -nostartfiles
  "-march=${RVX_ARCH}"
  "-Wl,--defsym=__rvx_ram_size=${RVX_RAM_SIZE_IN_BYTES}"
  "-Wl,--defsym=__rvx_min_free_space=${RVX_MIN_FREE_SPACE_IN_BYTES}"
  "-T${CMAKE_CURRENT_LIST_DIR}/rvx.ld"
)

target_sources(rvx_sdk INTERFACE
  "${RVX_SOURCE_DIR}/rvx_startup.S"
  "${RVX_SOURCE_DIR}/rvx_i2c.c"
  "${RVX_SOURCE_DIR}/rvx_trap.c"
)

function(rvx_generate_boot_image TARGET_NAME)
  file(RELATIVE_PATH rel_path ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})

  add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O verilog --verilog-data-width=4 $<TARGET_FILE:${TARGET_NAME}> $<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.mem
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${TARGET_NAME}> $<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.bin
    COMMAND ${CMAKE_OBJDUMP} -D $<TARGET_FILE:${TARGET_NAME}> > $<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.disasm
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${TARGET_NAME}> $<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.elf
    COMMAND ${CMAKE_COMMAND} -E echo ""
    COMMAND ${CMAKE_COMMAND} -E echo "Generated files:"
    COMMAND ${CMAKE_COMMAND} -E echo ""
    COMMAND ${CMAKE_COMMAND} -E echo "Boot image \\(SPI flash\\): ${rel_path}/${TARGET_NAME}.bin"
    COMMAND ${CMAKE_COMMAND} -E echo "Boot image \\(FPGA/TCM\\):  ${rel_path}/${TARGET_NAME}.mem"
    COMMAND ${CMAKE_COMMAND} -E echo "ELF binary:             ${rel_path}/${TARGET_NAME}.elf"
    COMMAND ${CMAKE_COMMAND} -E echo "Disassembly:            ${rel_path}/${TARGET_NAME}.disasm"
    COMMAND ${CMAKE_COMMAND} -E echo ""
  )

  set_property(TARGET ${TARGET_NAME} APPEND PROPERTY ADDITIONAL_CLEAN_FILES
    $<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.bin
    $<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.elf
    $<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.mem
    $<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.disasm
  )
endfunction()