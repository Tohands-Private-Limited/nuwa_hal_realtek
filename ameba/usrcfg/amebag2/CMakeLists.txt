# Copyright (c) 2024 Realtek Semiconductor Corp.
# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)
zephyr_library_sources_ifdef(CONFIG_MCUBOOT
	ameba_bootcfg.c
	ameba_flashcfg.c
)
zephyr_library_sources_ifdef(CONFIG_PM ameba_sleepcfg.c)
zephyr_library_sources_ifdef(CONFIG_SDHC_AMEBA ameba_intfcfg.c)
zephyr_library_sources_ifdef(CONFIG_WIFI_AMEBA ameba_wifi_country_code_table_usrcfg.c)
