import io

P = r'D:\deepseek\pn_port\components\pn_board_shim\pn_board_init.c'
s = io.open(P, encoding='utf-8', errors='replace').read()

old_begin = 'bool pn_device_sleep_handoff_begin(void) { return false; }'
new_begin = '''bool pn_device_sleep_handoff_begin(void) {
    /* 本机不进入浅睡：直接放行后续“准备睡眠”流程，锁屏保持轮询。 */
    return true;
}'''

old_until = 'bool pn_device_sleep_until_key(void) { return false; }'
new_until = '''bool pn_device_sleep_until_key(void) {
    /* 轮询 AI/BOOT 键（GPIO61，低有效）最多 30 秒；按下即视为唤醒，
     * 超时也返回，让上层重新评估锁屏状态而不是死等。 */
    for (int i = 0; i < 1500; i++) {
        if (gpio_get_level(61) == 0) return true;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return true;
}'''

changed = False
if old_begin in s:
    s = s.replace(old_begin, new_begin, 1)
    changed = True
if old_until in s:
    s = s.replace(old_until, new_until, 1)
    changed = True

if changed:
    io.open(P, 'w', encoding='utf-8', newline='\n').write(s)
print('wake path patched:', changed)
