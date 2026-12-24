# Standalone FreeRTOS bring-up for the OSPTek ESP32-P4C5 dev board (phase A of
# devplan/osptek-p4c5.md): proves boot, UART console, flash, PSRAM and FreeRTOS
# SMP on the bare board before the BMDS layers go on top. Not part of the BMDS
# build — its own ESP-IDF project:
#   idf.py -S bringup/osptek_p4c5 -B bringup/osptek_p4c5/build set-target esp32p4
#   idf.py -S bringup/osptek_p4c5 -B bringup/osptek_p4c5/build build
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(bmds_bringup_p4c5)
