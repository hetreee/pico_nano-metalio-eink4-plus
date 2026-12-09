# 预编译固件

| 项 | 值 |
|---|---|
| 文件 | `pico_nano_v136_latest.bin` |
| 大小 | 5856592 字节 |
| SHA-256 | `6B672ACC411A4385CFD750594F825BBE93865433E6098AC6ABC543FFD29238FE` |
| 源码版本 | `225e30d`（pico_nano v1.3.6 移植） |
| 烧录地址 | **0x0**（合并镜像，含 bootloader + 分区表 + 应用） |
| 目标芯片 | ESP32-S31 |

## 刷机

### 网页刷机（推荐）

1. 打开 https://burner.cloudzao.com/zh/registry
2. 选择 **Metalio E-Ink4 Plus**
3. 点「烧录本地固件」，选择本目录的 `.bin`
4. **烧录起始地址填 0x0**
5. 首次刷写建议开启「烧录前整片擦除」（会清空书籍与设置）；后续升级时关闭以保留数据

### 本地刷机

```
esptool --chip esp32s31 --port COMx -b 460800 write-flash 0x0 pico_nano_v136_latest.bin
```

### 进入下载模式

长按电源 8 秒关机后 → 按住 AI 键 + 短按电源 2 秒 → 松开。

## 注意

- 本固件为**整片合并镜像**，必须从 **0x0** 烧录；单独烧 `pico_nano.bin` 到 0x20000 的方式不适用于本文件。
- 校验 SHA-256 后再刷，避免下载损坏。
