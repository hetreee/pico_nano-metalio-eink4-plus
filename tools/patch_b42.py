import io

A = r'D:\deepseek\pn_port\components\pn_app\app_main.c'
a = io.open(A, encoding='utf-8', errors='replace').read()

if 'rip_stat_task' not in a:
    fn = '''
extern unsigned g_rip_arm, g_rip_sel_ok;
static void rip_stat_task(void *arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(20000));
        ESP_LOGI("RIPSTAT", "arm=%u sel=%u", g_rip_arm, g_rip_sel_ok);
    }
}

'''
    i = a.find('static void device_task(void *arg){')
    if i < 0:
        raise SystemExit('device_task not found')
    a = a[:i] + fn + a[i:]
    a = a.replace('    pn_device_power_init();',
                  '    pn_device_power_init();\n    xTaskCreate(rip_stat_task, "ripstat", 3072, NULL, 1, NULL);', 1)
    io.open(A, 'w', encoding='utf-8', newline='\n').write(a)

print('ok:', 'rip_stat_task' in io.open(A, encoding='utf-8').read())
