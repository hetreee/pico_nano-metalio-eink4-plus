import io

P = r'D:\deepseek\pn_port\components\pn_app\device_ripple.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'RIPSELF' not in s:
    # 自包含：计数 + 独立任务打印（不依赖 app_main 作用域）
    head = '''
/* ---- 白推自检（自包含，不依赖上层） ---- */
static unsigned s_rip_lk, s_rip_bad, s_rip_rnull, s_rip_entered;
static void rip_self_task(void *arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(15000));
        ESP_LOGI("RIPSELF", "entered=%u lk=%u bad=%u rnull=%u",
                 s_rip_entered, s_rip_lk, s_rip_bad, s_rip_rnull);
    }
}
static void rip_self_spawn(void) {
    static bool spawned;
    if (!spawned) { spawned = true; xTaskCreate(rip_self_task, "ripself", 3072, NULL, 1, NULL); }
}
'''
    # 插到文件顶部（include 之后最稳：直接放最前）
    s = head + s

    # select 被调用时：计数并启动任务
    s = s.replace('bool pn_device_ripple_select(int mode,',
                  'bool pn_device_ripple_select(int mode,', 1)
    k = s.find('bool pn_device_ripple_select(')
    b = s.find('{', k) + 1
    s = s[:b] + '\n    s_rip_entered++; rip_self_spawn();' + s[b:]

    # lookup 计数
    k2 = s.find('static void IRAM_ATTR ripple_lookup(')
    b2 = s.find('{', k2) + 1
    s = s[:b2] + '\n    s_rip_lk++; if (!active.rows) s_rip_rnull++;' + s[b2:]

    # invalid 计数
    s = s.replace('active.invalid=true;', 'active.invalid=true; s_rip_bad++;', 1)

    # 需要的头（幂等）
    for inc in ('#include "freertos/FreeRTOS.h"', '#include "freertos/task.h"'):
        if inc not in s:
            s = inc + '\n' + s
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'RIPSELF' in io.open(P, encoding='utf-8').read())
