/* boot_probe.c —— 迁移期启动探针（构造器阶段打点），定位启动卡点后删除 */
#include "esp_rom_sys.h"

__attribute__((constructor(101))) static void probe_ctor_101(void) {
    esp_rom_printf("\n[PROBE] ctor 101 reached\n");
}

__attribute__((constructor(200))) static void probe_ctor_200(void) {
    esp_rom_printf("[PROBE] ctor 200 reached\n");
}

__attribute__((constructor(500))) static void probe_ctor_500(void) {
    esp_rom_printf("[PROBE] ctor 500 reached\n");
}
