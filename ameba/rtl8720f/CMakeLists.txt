# Copyright (c) 2026 Realtek Semiconductor Corp.
# SPDX-License-Identifier: Apache-2.0

zephyr_compile_options(-mcmse)

set(LIB_PATH ${ZEPHYR_CURRENT_MODULE_DIR}/zephyr/blobs/ameba/${CONFIG_SOC_SERIES}/lib)
zephyr_link_libraries(${LIB_PATH}/lib_chipinfo.a)
if(CONFIG_TRUSTED_EXECUTION_NONSECURE)
  # NS cannot run the secure ROM: link the RAM copy of the ROM drivers
  zephyr_link_libraries(${LIB_PATH}/lib_rom_tz.a)
else()
  # SYSTIMER_* is not in the secure ROM
  zephyr_link_libraries(${LIB_PATH}/lib_rom.a)
endif()
zephyr_link_libraries_ifdef(CONFIG_MCUBOOT ${LIB_PATH}/lib_bootloader.a)

zephyr_link_libraries_ifdef(CONFIG_PM
  ${LIB_PATH}/lib_pmc.a
)

zephyr_include_directories(
  include
  source/fwlib/include
  source/fwlib/include/rom
  source/loader/bootloader
  source/loader/mcuboot
)

# used by common
zephyr_library_sources(
  source/fwlib/ram_common/ameba_reset.c
  source/fwlib/ram_common/ameba_clk.c
  source/fwlib/ram_common/ameba_pll.c
  source/fwlib/ram_common/ameba_gpio.c
  source/fwlib/ram_common/ameba_arch.c
  source/fwlib/ram_common/ameba_ipc_api.c
  source/fwlib/ram_common/ameba_ipc_ram.c
  source/fwlib/ram_common/ameba_rtc.c
)

# used by driver, need use zephyr_library_sources_ifdef
zephyr_library_sources_ifdef(CONFIG_ADC_AMEBA source/fwlib/ram_common/ameba_adc.c)
zephyr_library_sources_ifdef(CONFIG_I2S_AMEBA source/fwlib/ram_common/ameba_audio_clock.c)
zephyr_library_sources_ifdef(CONFIG_SOC_FLASH_AMEBA source/fwlib/ram_common/ameba_flash_ram.c)
zephyr_library_sources_ifdef(CONFIG_DMA_AMEBA source/fwlib/ram_common/ameba_gdma_ram.c)
zephyr_library_sources_ifdef(CONFIG_I2C_AMEBA source/fwlib/ram_common/ameba_i2c.c)
zephyr_library_sources_ifdef(CONFIG_SPI_AMEBA source/fwlib/ram_common/ameba_spi.c)
zephyr_library_sources_ifdef(CONFIG_I2S_AMEBA source/fwlib/ram_common/ameba_sport.c)
zephyr_library_sources_ifdef(CONFIG_COUNTER_TMR_AMEBA source/fwlib/ram_common/ameba_tim.c)
zephyr_library_sources_ifdef(CONFIG_COUNTER_TMR_AMEBA source/fwlib/ram_common/ameba_ups.c)
zephyr_library_sources_ifdef(CONFIG_UART_AMEBA source/fwlib/ram_common/ameba_uart.c)
zephyr_library_sources_ifdef(CONFIG_TEMP_AMEBA source/fwlib/ram_common/ameba_adc.c)
zephyr_library_sources_ifdef(CONFIG_TEMP_AMEBA source/fwlib/ram_common/ameba_thermal.c)
zephyr_library_sources_ifdef(CONFIG_PWM_AMEBA source/fwlib/ram_common/ameba_tim.c)
zephyr_library_sources_ifdef(CONFIG_WDT_AMEBA source/fwlib/ram_common/ameba_wdg.c)
zephyr_library_sources_ifdef(CONFIG_GPIO_AMEBA source/fwlib/ram_common/ameba_pinmux.c)

zephyr_library_sources_ifdef(CONFIG_PM
  source/fwlib/ram_common/ameba_pmu.c
  source/fwlib/ram_common/ameba_pmctimer.c
  source/fwlib/ram_common/ameba_psram.c
  source/fwlib/ram_common/ameba_pmc_com.c
  source/fwlib/ram_common/ameba_aontimer.c
  source/fwlib/ram_km55tz/ameba_pmc.c
)

zephyr_library_sources_ifdef(CONFIG_MCUBOOT
  source/loader/bootloader/bootloader_km55tz.c
  source/loader/bootloader/bootloader_clk.c
  source/loader/mcuboot/boot_prepare.c
  source/fwlib/ram_common/ameba_psram.c
  source/fwlib/ram_common/ameba_ldo.c
  source/fwlib/ram_km55tz/ameba_flashclk.c
  source/fwlib/ram_km55tz/ameba_nor_flash.c
)

if(CONFIG_TRUSTED_EXECUTION_NONSECURE)
  zephyr_link_libraries(-T${CMAKE_CURRENT_SOURCE_DIR}/ld/ameba_rom_symbol_acut.ld)
else()
  # Secure image without TrustZone: link the secure ROM symbols
  zephyr_link_libraries(-T${CMAKE_CURRENT_SOURCE_DIR}/ld/ameba_rom_symbol_acut_s.ld)
endif()
ameba_rom_libc_wrap(strcpy strncpy)
