import io

P = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

if 'ild_task' in s:
    print('already has ild_task')
else:
    # 1) 任务函数（定义在 device_task 之前）
    fn = '''
extern uint32_t g_ild_dirty; extern uint8_t g_ild_out[6]; extern unsigned g_ild_hits;
static void ild_task(void *arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(30000));
        ESP_LOGI(TAG, "ILDBG hits=%u dirty=%u out=%02x%02x%02x%02x",
                 g_ild_hits, (unsigned)g_ild_dirty,
                 g_ild_out[0], g_ild_out[1], g_ild_out[2], g_ild_out[3]);
    }
}

'''
    i = s.find('static void device_task(void *arg){')
    if i < 0:
        raise SystemExit('device_task not found')
    s = s[:i] + fn + s[i:]

    # 2) 创建任务（一次性：紧跟 power_init 之后）
    anchor = '    pn_device_power_init();'
    if anchor not in s:
        raise SystemExit('power_init anchor missing')
    s = s.replace(anchor, anchor + '\n    xTaskCreate(ild_task, "ild", 3072, NULL, 1, NULL);', 1)

    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)

print('ok:', 'ild_task' in io.open(P, encoding='utf-8').read())
