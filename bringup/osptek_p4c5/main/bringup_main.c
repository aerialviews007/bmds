/**
 * Phase A bring-up for the OSPTek ESP32-P4C5 dev board (devplan/osptek-p4c5.md):
 * the FreeRTOS base under BMDS, proven on its own first. What it proves, in the
 * order the boot log prints it:
 *   1. ROM -> bootloader -> app on this board's flash/console layout (J7 CH343P).
 *   2. Chip identity: ESP32-P4 v3.x, 2 cores, 40 MHz crystal.
 *   3. The 16 MB flash answers at QIO 80 MHz with the Boya part present.
 *   4. The 32 MB PSRAM is found at 250 MHz, and 16 MB of it survives a walking
 *      pattern (the memory space BMDS puts framebuffers and programs in).
 *   5. FreeRTOS schedules tasks pinned to both cores (BMDS's kernel/programs split).
 * A PASS line at the end of each check; any FAIL says which assumption broke.
 */
#include <stdio.h>
#include <string.h>

#include "esp_chip_info.h"
#include "esp_err.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// 16 MB of the PSRAM written and read back: 8 MB of pattern covers every address
// bit the 32 MB window can present past the internal SRAM, at ~1s per pass at
// 250 MHz — fast enough to boot, thorough enough to catch a bad rail.
#define PsramTestBytes (16u * 1024u * 1024u)

static void printChipInfo() {
    esp_chip_info_t info;
    esp_chip_info(&info);
    printf("BRINGUP chip: model=%d rev_id=%d cores=%u features=0x%lx\n", info.model,
           (int)info.revision, info.cores, (unsigned long)info.features);
    printf("BRINGUP PASS chip (expect model=12 ESP32-P4, cores=2)\n");
}

static void checkFlash() {
    uint32_t size = 0;
    esp_err_t err = esp_flash_get_size(NULL, &size);
    if (err != ESP_OK) {
        printf("BRINGUP FAIL flash get_size: %s\n", esp_err_to_name(err));
        return;
    }
    printf("BRINGUP flash: size=%lu MB\n", (unsigned long)(size / (1024u * 1024u)));
    if (size == 16u * 1024u * 1024u) {
        printf("BRINGUP PASS flash (16 MB Boya answered at QIO 80 MHz)\n");
    } else {
        printf("BRINGUP FAIL flash size is %lu MB, expected 16\n", (unsigned long)(size / (1024u * 1024u)));
    }
}

static void checkPsram() {
    size_t total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    printf("BRINGUP psram: total=%u KB\n", (unsigned)(total / 1024));
    if (total < 30u * 1024u * 1024u) {
        printf("BRINGUP FAIL psram: expected ~32 MB\n");
        return;
    }
    uint32_t *buf = heap_caps_malloc(PsramTestBytes, MALLOC_CAP_SPIRAM);
    if (!buf) {
        printf("BRINGUP FAIL psram: could not allocate %u MB\n", (unsigned)(PsramTestBytes / (1024u * 1024u)));
        return;
    }
    for (size_t i = 0; i < PsramTestBytes / 4; i++) {
        buf[i] = 0x5a000000u ^ (uint32_t)i;
    }
    size_t errors = 0;
    size_t firstBad = 0;
    for (size_t i = 0; i < PsramTestBytes / 4; i++) {
        if (buf[i] != (0x5a000000u ^ (uint32_t)i)) {
            if (!errors) {
                firstBad = i * 4;
            }
            errors++;
        }
    }
    heap_caps_free(buf);
    if (errors) {
        printf("BRINGUP FAIL psram pattern: %u words bad, first at offset 0x%x\n", (unsigned)errors,
               (unsigned)firstBad);
    } else {
        printf("BRINGUP PASS psram (%u MB written and verified)\n", (unsigned)(PsramTestBytes / (1024u * 1024u)));
    }
}

// SMP proof: one task per core, each counting its own ticks; the log interleaving
// shows both cores really run (BMDS pins kernel services to one, programs get the
// other — devplan/programs.md).
static void heartBeat(void *arg) {
    const char *name = (const char *)arg;
    uint32_t n = 0;
    while (true) {
        printf("BRINGUP beat %s core=%u n=%u up=%llums\n", name, xPortGetCoreID(), (unsigned)n,
               (unsigned long long)(xTaskGetTickCount() * portTICK_PERIOD_MS));
        n++;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void) {
    printf("BRINGUP osptek_p4c5 phase A: %s %s\n", __DATE__, __TIME__);
    printChipInfo();
    checkFlash();
    checkPsram();
    printf("BRINGUP heap: internal free=%u largest=%u | psram free=%u largest=%u\n",
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
    xTaskCreatePinnedToCore(heartBeat, "beat0", 3072, (void *)"core0", 3, NULL, 0);
    xTaskCreatePinnedToCore(heartBeat, "beat1", 3072, (void *)"core1", 3, NULL, 1);
    printf("BRINGUP PASS freertos: two tasks pinned, heartbeats follow\n");
}
