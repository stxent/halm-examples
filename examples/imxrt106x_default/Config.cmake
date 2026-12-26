# Copyright (C) 2024 xent
# Project is distributed under the terms of the GNU General Public License v3.0

# Set family name
set(FAMILY "IMXRT")
# Set platform type
set(PLATFORM "IMXRT106X")

# Memory regions for all flashless parts
math(EXPR MEMORY_ADDRESS_FLEXSPI1 "0x60000000")
math(EXPR MEMORY_ADDRESS_FLEXSPI2 "0x70000000")
math(EXPR MEMORY_ADDRESS_DTCM "0x20000000")
math(EXPR MEMORY_ADDRESS_ITCM "0x00000000")
math(EXPR MEMORY_ADDRESS_OCRAM "0x20200000")
math(EXPR MEMORY_ADDRESS_SEMC "0x80000000")

# Size of external or integrated NOR flash memory
math(EXPR MEMORY_SIZE_FLASH "4 * 1024 * 1024")
# Size of the dedicated OCRAM2 region
math(EXPR MEMORY_SIZE_OCRAM "512 * 1024")
# Size of external SDRAM memory
math(EXPR MEMORY_SIZE_SDRAM "4 * 1024 * 1024")

math(EXPR RAM_LENGTH "${MEMORY_SIZE_OCRAM} / 2")
math(EXPR RAM_ORIGIN "${MEMORY_ADDRESS_OCRAM}")

# Linker script settings
if(TARGET_NOR)
    if(USE_DFU)
        set(DFU_LENGTH 131072)
    else()
        set(DFU_LENGTH 0)
    endif()

    # Integrated NOR flash memory
    math(EXPR ROM_LENGTH "${MEMORY_SIZE_FLASH} - ${DFU_LENGTH}")
    math(EXPR ROM_ORIGIN "${MEMORY_ADDRESS_FLEXSPI2} + ${DFU_LENGTH}")
    set(DISABLE_LITERAL_POOL ON)
elseif(TARGET_SDRAM)
    math(EXPR ROM_LENGTH "${MEMORY_SIZE_SDRAM}")
    math(EXPR ROM_ORIGIN "${MEMORY_ADDRESS_SEMC}")
    set(DISABLE_LITERAL_POOL ON)
elseif(TARGET_SRAM)
    math(EXPR ROM_LENGTH "${MEMORY_SIZE_OCRAM} - ${RAM_LENGTH}")
    math(EXPR ROM_ORIGIN "${MEMORY_ADDRESS_OCRAM} + ${RAM_LENGTH}")
else()
    if(USE_DFU)
        set(DFU_LENGTH 131072)
    else()
        set(DFU_LENGTH 0)
    endif()

    # External NOR flash memory
    math(EXPR ROM_LENGTH "${MEMORY_SIZE_FLASH} - ${DFU_LENGTH}")
    math(EXPR ROM_ORIGIN "${MEMORY_ADDRESS_FLEXSPI1} + ${DFU_LENGTH}")
    set(DISABLE_LITERAL_POOL ON)
endif()

# Define template list
set(TEMPLATES_LIST
        dma_memcopy
        lifetime
        serial
        serial_dma
        systick
        timer_pit=timer:TIMER_SUFFIX=PIT
        usb_cdc
)
