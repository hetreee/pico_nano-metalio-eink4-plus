# M4-3 交接：阅读器接线（下次一次性完成）

## 已完成（真机验证）

| 步骤 | 内容 | 证据 |
|---|---|---|
| 1 | 帧缓冲池 + `pn_display_init` | `display init ok, buffers=2` |
| 2 | 调度↔扫描闭环 | `job page=1 profile=0 ok 133ms` |
| 3 | `present` 回调 | `present: page=1 profile=1 ok` / `705ms`（GL16） |
| 4 | 旋转映射 | 三标记落在左上/右上/左下，右下无残留 |

**链路**：`pn_reader 帧 → reader_present → pn_display_publish → pn_display_start(job) → pn_scan_commit/refresh → epdiy → 面板`

## 待完成的胶水层（约 300 行，一次写完 + 三轮复审）

### 1) 内存池（`pn_core/include/pn_alloc.h`）

```c
int pn_pool_init(pn_pool_t *pool, size_t limit,
                 pn_malloc_fn alloc, pn_free_fn release, void *ctx);
void *pn_alloc_tagged(pn_pool_t *pool, pn_memory_tag_t tag, size_t bytes);
```
包一层 PSRAM 分配器即可；limit 建议先给 10 MB（PSRAM 余量 ~14 MB）。

### 2) SD 挂载

- 用 CloudZao 的 SD 初始化（本机实测 **4-bit / 40 MHz** 可用）；
- 挂载点选 `/sdcard`，`book_path` 直接传 VFS 路径。

### 3) 阅读器打开（`pn_reader_app.h`）

```c
pn_status_t pn_reader_app_open(pn_reader_app_t *app, pn_pool_t *pool,
                               const char *book_path, const char *font_path,
                               const char *state_dir, int pixels, uint64_t now_ms);
```
路径式入口，不需要 media 句柄（`_on_media` 版本可后续再换）。

### 4) 事件循环

```c
for (;;) {
    pn_reader_app_tick(&app, now_ms());
    if (touch_poll(&action)) {
        pn_reader_app_step(&app, action, now_ms(), reader_present, &display);
    }
    vTaskDelay(pdMS_TO_TICKS(20));
}
```

## 字体放置结论（用户提问）

| 维度 | SD | flash 内嵌 |
|---|---|---|
| flash 占用 | 0 | 10 MB 级 |
| 稳态开销 | 同样（靠字形缓存） | 同样 |
| 打开延迟 | 一次读 ~10 MB ≈ 0.5 s | 更低 |
| 灵活性 | 可随时换字体 | 需重刷 |

**采用**：字体文件放 **SD**，字形图集缓存进 **PSRAM**，UI 小字体可内嵌 flash。

## 已知常量（勿改）

| 项 | 值 |
|---|---|
| 面板 | E0470A14-AF，原生 1216×684，逻辑 684×1216 |
| 旋转映射 | `nx = y`，`ny = (684-1) - x` |
| VCOM | −1290 mV（`VCOM_MV 1290`） |
| 刷新档位实测 | GC16 608 / GL16 603 / DU 273 / CRISP 602 / FAST 273 / RIPPLE 248 ms |
| 白推 | 每模式 RAM 复制 LUT，最后一相 (15,15) 改 ERASE |
| 局刷→全刷 | 24 次 |
| 控制台 | USB-Serial/JTAG |

## 下次开工顺序（严格）

1. 包 PSRAM 分配器 → `pn_pool_init`；
2. SD 挂载（复用 CloudZao 初始化）；
3. `pn_reader_app_open` 打开一本测试 EPUB（先放一小本在 SD）；
4. 事件循环 + `reader_present`；
5. 验收：打开 ≤3 s、翻页 ≤600 ms；
6. **每步三轮复审**（逻辑/边界 → 编译零警告 → 需求对照），有问题立即修正再复审。
