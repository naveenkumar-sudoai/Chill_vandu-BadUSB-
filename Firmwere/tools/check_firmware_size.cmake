# Fail the build if the firmware image would overlap the reserved QSPI
# fallback-configuration region at byte offset 0x00C00000 (12 MiB).
if(NOT EXISTS "${BIN_FILE}")
    message(FATAL_ERROR "Firmware binary not found: ${BIN_FILE}")
endif()

file(SIZE "${BIN_FILE}" FIRMWARE_SIZE)
if(FIRMWARE_SIZE GREATER_EQUAL CFG_OFFSET)
    math(EXPR LIMIT_MIB "${CFG_OFFSET} / 1048576")
    message(FATAL_ERROR
        "Firmware is ${FIRMWARE_SIZE} bytes, which overlaps the QSPI "
        "fallback configuration region (offset ${CFG_OFFSET}, ${LIMIT_MIB} MiB).")
endif()
