# Copyright (c) 2024 Realtek Semiconductor Corp.
# SPDX-License-Identifier: Apache-2.0

zephyr_compile_options(-mcmse)

set(LIB_PATH ${ZEPHYR_CURRENT_MODULE_DIR}/zephyr/blobs/ameba/${CONFIG_SOC_SERIES}/lib)
zephyr_link_libraries(${LIB_PATH}/lib_chipinfo.a)
zephyr_link_libraries_ifdef(CONFIG_MCUBOOT ${LIB_PATH}/lib_bootloader.a)

set(WIFI_LIB_PATH ${LIB_PATH})
zephyr_link_libraries_ifdef(CONFIG_WIFI_AMEBA
  ${WIFI_LIB_PATH}/lib_wifi_whc_ipc_host.a
  ${WIFI_LIB_PATH}/lib_rtw_event.a
  ${WIFI_LIB_PATH}/lib_wpa_lite.a
  ${WIFI_LIB_PATH}/lib_wifi_common.a
  ${WIFI_LIB_PATH}/lib_coex_api.a
  ${WIFI_LIB_PATH}/lib_wifi_rtk_app.a
  ${WIFI_LIB_PATH}/lib_whc_ap.a
)

zephyr_link_libraries_ifdef(CONFIG_USB_DEVICE_AMEBA
  ${LIB_PATH}/lib_usbd.a
)

zephyr_link_libraries_ifdef(CONFIG_USB_HOST_AMEBA
  ${LIB_PATH}/lib_usbh.a
)

zephyr_library_sources_ifdef(CONFIG_USBH_UVC source/fwlib/ram_common/ameba_uvc.c)

zephyr_link_libraries_ifdef(CONFIG_PM
  ${LIB_PATH}/lib_pmc.a
)

zephyr_include_directories(
  include
  source/fwlib/include
  source/fwlib/include/cmsis
  source/fwlib/include/rom
  source/app/monitor/include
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
zephyr_library_sources_ifdef(CONFIG_CAN_AMEBA_CAN source/fwlib/ram_common/ameba_can.c)
zephyr_library_sources_ifdef(CONFIG_ETH_AMEBA source/fwlib/ram_common/ameba_phy8201f.c)
zephyr_library_sources_ifdef(CONFIG_ETH_AMEBA source/fwlib/ram_common/ameba_ethernet.c)
zephyr_library_sources_ifdef(CONFIG_AMEBA_LCDC source/fwlib/ram_common/ameba_lcdc.c)
zephyr_library_sources_ifdef(CONFIG_MIPI_DBI_AMEBA_LCDC source/fwlib/ram_common/ameba_lcdc.c)
zephyr_library_sources_ifdef(CONFIG_INPUT_CTC_AMEBA source/fwlib/ram_common/ameba_captouch.c)
zephyr_library_sources_ifdef(CONFIG_I2S_AMEBA source/fwlib/ram_common/ameba_audio_clock.c)
zephyr_library_sources_ifdef(CONFIG_AUDIO_AMEBA_DMIC source/fwlib/ram_common/ameba_codec.c)
zephyr_library_sources_ifdef(CONFIG_SOC_FLASH_AMEBA source/fwlib/ram_common/ameba_flash_ram.c)
zephyr_library_sources_ifdef(CONFIG_DMA_AMEBA source/fwlib/ram_common/ameba_gdma_ram.c)
zephyr_library_sources_ifdef(CONFIG_I2C_AMEBA source/fwlib/ram_common/ameba_i2c.c)
zephyr_library_sources_ifdef(CONFIG_SPI_AMEBA source/fwlib/ram_common/ameba_spi.c)
zephyr_library_sources_ifdef(CONFIG_I2S_AMEBA source/fwlib/ram_common/ameba_sport.c)
zephyr_library_sources_ifdef(CONFIG_COUNTER_TMR_AMEBA source/fwlib/ram_common/ameba_tim.c)
zephyr_library_sources_ifdef(CONFIG_COUNTER_TMR_AMEBA source/fwlib/ram_common/ameba_ups.c)
if(CONFIG_UART_AMEBA OR CONFIG_REALTEK_AMEBA_ZEPHYR_BT)
    zephyr_library_sources(source/fwlib/ram_common/ameba_uart.c)
endif()
zephyr_library_sources_ifdef(CONFIG_TEMP_AMEBA source/fwlib/ram_common/ameba_thermal.c)
zephyr_library_sources_ifdef(CONFIG_WIFI_AMEBA source/fwlib/ram_common/ameba_pmu.c)
zephyr_library_sources_ifdef(CONFIG_WIFI_AMEBA source/fwlib/ram_common/ameba_pmctimer.c)
zephyr_library_sources_ifdef(CONFIG_AMEBA_PPE source/fwlib/ram_common/ameba_ppe.c)
zephyr_library_sources_ifdef(CONFIG_SDHC_AMEBA source/fwlib/ram_common/ameba_sd.c)
zephyr_library_sources_ifdef(CONFIG_SDHC_AMEBA source/fwlib/ram_common/ameba_sd_host.c)
zephyr_library_sources_ifdef(CONFIG_PWM_AMEBA source/fwlib/ram_common/ameba_tim.c)

zephyr_library_sources_ifdef(CONFIG_PM
  source/fwlib/ram_common/ameba_pmu.c
  source/fwlib/ram_common/ameba_pmctimer.c
  source/fwlib/ram_common/ameba_psram.c
  source/fwlib/ram_common/ameba_pmc_com.c
  source/fwlib/ram_common/ameba_aontimer.c
  source/fwlib/ram_km4tz/ameba_pmc.c
)

zephyr_library_sources_ifdef(CONFIG_MCUBOOT
  source/loader/bootloader/bootloader_km4tz.c
  source/loader/bootloader/bootloader_clk.c
  source/loader/bootloader/boot_ota_km4tz.c
  source/loader/mcuboot/boot_prepare.c
  source/fwlib/ram_common/ameba_psram.c
  source/fwlib/ram_common/ameba_ldo.c
  source/fwlib/ram_km4tz/ameba_flashclk.c
  source/fwlib/ram_km4tz/ameba_nor_flash.c
)

if(CONFIG_MCUBOOT)
  zephyr_link_libraries(-T${CMAKE_CURRENT_SOURCE_DIR}/ld/ameba_rom_symbol_bcut_s.ld)
else()
  zephyr_link_libraries(
    -T${CMAKE_CURRENT_SOURCE_DIR}/ld/ameba_rom_symbol_bcut.ld
    -T${CMAKE_CURRENT_SOURCE_DIR}/ld/ameba_rom_symbol_bcut_wifi.ld
  )
endif()
ameba_rom_libc_wrap(strcpy strncpy)

add_subdirectory_ifdef(CONFIG_AMEBA_MJPEG source/fwlib/jpeg_decoder)
