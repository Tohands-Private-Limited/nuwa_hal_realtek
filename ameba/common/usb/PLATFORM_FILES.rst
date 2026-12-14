Platform files of the USB stack
===============================

The USB stack under ``common/usb`` is synced from ``component/usb`` of the Ameba SDK. Every file
there is shared and kept byte for byte equal to its SDK counterpart, except the platform files
below: each has the path and name of an SDK file but holds the Zephyr implementation of nuwa, or
exists on nuwa only. Each one says so in its header (``PLATFORM FILE``).

Rules
-----

* Skip the platform files when syncing. Check one by hand when the SDK changes the interface it
  implements, e.g. a header it includes.
* Keep platform code in these files: no ``#ifdef __ZEPHYR__`` in the shared ones. A shared build
  file takes the Zephyr build through a Kconfig symbol of the same name, e.g. ``VFS_USB_HOST``.
* "Byte for byte" is after the text cleanup of the nuwa pre-commit hook: no trailing whitespace,
  a newline at the end of each file.

Files
-----

.. list-table::
   :header-rows: 1

   * - Path
     - nuwa
     - Ameba SDK
   * - ``CMakeLists.txt``
     - Zephyr library build entry
     - ``ameba_add_*`` build entry
   * - ``Kconfig``
     - Zephyr Kconfig
     - menuconfig of the SDK
   * - ``host/msc/usbh_msc_disk.c``
     - Zephyr ``disk_access`` disk
     - FatFs diskio
   * - ``host/msc/usbh_msc_disk.h``
     - Nothing exported
     - FatFs driver
   * - ``common/app/usb_eth_itf.c``
     - Zephyr network interface
     - lwIP network interface, ``usb_eth_itf.h`` shared
   * - ``common/app/usb_audio_adapter.c``
     - Zephyr I2S and codec
     - AudioTrack, ``usb_audio_adapter.h`` shared
   * - ``common/class/dlist.h``
     - nuwa only
     - In ``component/os``, not in ``component/usb``
