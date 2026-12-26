# The OSPTek ESP32-P4C5's Wi-Fi coprocessor firmware (devplan/update.md §22, network.md §38):
# Espressif's esp-hosted coprocessor (thirdparty/esp_hosted) for the ESP32-C5, on SDIO in packet
# mode, with the C5's partition table. The board's update package carries the image (section 6);
# the main firmware writes it into the C5 over esp-hosted's OTA calls. Built by the board's build
# (CMakeLists.txt's coprocessor target), or by hand:
#   idf.py -B build-c5 -C coprocessor/esp32c5 set-target esp32c5 build
#
# The board also ships a preflashed Espressif ESP-Hosted v2.12.9 image (osptek's
# devboard-esp32p4c5_module, firmware/): BMDS's host works with it as-is, and this project is what
# keeps the slave updatable from the host afterwards.

cmake_minimum_required(VERSION 3.22)

get_filename_component(BMDS_REPOSITORY "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(EXTRA_COMPONENT_DIRS ${BMDS_REPOSITORY}/thirdparty/esp_hosted)

set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig") # not the source folder
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# This machine's paths out of the image (as the firmware's: devplan/debuginfo.md §13b).
idf_build_set_property(COMPILE_OPTIONS "-ffile-prefix-map=${BMDS_REPOSITORY}=/BMDS" APPEND)
project(coprocessor) # coprocessor.bin, as every coprocessor/ project
idf_component_register(SRCS "main.c" PRIV_REQUIRES esp_hosted nvs_flash esp_event)
