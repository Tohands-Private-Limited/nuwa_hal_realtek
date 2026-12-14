# Copyright (c) 2024 Realtek Semiconductor Corp.
# SPDX-License-Identifier: Apache-2.0

# PLATFORM FILE, see PLATFORM_FILES.rst. The class lists are the SDK's own device/class.cmake
# and host/class.cmake, reused verbatim:
# they only call the two list helpers below and read the CONFIG_ symbols, which Zephyr sets
# under the same names.

function(ameba_list_append list_name)
  set(${list_name} ${${list_name}} ${ARGN} PARENT_SCOPE)
endfunction()

function(ameba_list_append_if condition list_name)
  if(${condition})
    set(${list_name} ${${list_name}} ${ARGN} PARENT_SCOPE)
  endif()
endfunction()

set(c_CMPT_USB_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(private_sources)
set(private_includes)

# common/class also holds dlist.h, which the SDK classes take from its OS layer (nuwa_glue)
zephyr_include_directories(
  common/core
  common/class
  common/app
)

if(CONFIG_USB_DEVICE_AMEBA)
  zephyr_include_directories(device/core)
  include(device/class.cmake)
endif()

if(CONFIG_USB_HOST_AMEBA)
  zephyr_include_directories(host/core)
  # host/msc/usbh_msc_disk.c is a platform file, built by class.cmake with CONFIG_VFS_USB_HOST
  include(host/class.cmake)
endif()

# usb_eth_adapter.c and usb_audio_adapter.c of common/app are built by the class.cmake files above.
# usb_eth_itf.c is the network stack side, as lwIP builds it on the SDK
ameba_list_append_if(CONFIG_USB_ETH_ITF private_sources
  ${c_CMPT_USB_DIR}/common/app/usb_eth_itf.c
)

list(REMOVE_DUPLICATES private_sources)
list(REMOVE_DUPLICATES private_includes)

zephyr_include_directories(${private_includes})
zephyr_library_sources(${private_sources})
