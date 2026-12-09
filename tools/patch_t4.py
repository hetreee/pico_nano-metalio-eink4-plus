import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

# 去掉旧的包含，统一重排到最前
for inc in ('#include "freertos/FreeRTOS.h"\n',
            '#include "freertos/task.h"\n',
            '#include "esp_log.h"\n'):
    s = s.replace(inc, '')

header = ('#include "freertos/FreeRTOS.h"\n'
          '#include "freertos/task.h"\n'
          '#include "esp_log.h"\n')

if 'RIPSELF' not in s:
    selftest = '''
/* ---- 白推自检：自包含，不依赖上层作用域 ---- */
static unsigned s_entered, s_lk, s_bad, s_rnull;
static void rip_self_task(void *arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(15000));
        ESP_LOGI("RIPSELF", "entered=%u lk=%u bad=%u rnull=%u",
                 s_entered, s_lk, s_bad, s_rnull);
    }
}
static void rip_self_spawn(void) {
    static bool done;
    if (!done) { done = true; xTaskCreate(rip_self_task, "ripself", 3072, NULL, 1, NULL); }
}
'''
    s = header + selftest + s

    k = s.find('bool pn_device_ripple_select(')
    b = s.find('{', k) + 1
    s = s[:b] + '\n    s_entered++; rip_self_spawn();' + s[b:]

    k2 = s.find('static void IRAM_ATTR ripple_lookup(')
    b2 = s.find('{', k2) + 1
    s = s[:b2] + '\n    s_lk++; if (!active.rows) s_rnull++;' + s[b2:]

    s = s.replace('active.invalid=true;', 'active.invalid=true; s_bad++;', 1)
else:
    s = header + s

io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('ok:', 'RIPSELF' in io.open(P, encoding='utf-8').read())
