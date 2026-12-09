# 刷机并验证（对齐上游 OTA 布局）
# 用法: powershell -File tools/flash_verify.ps1
$ErrorActionPreference = 'Stop'
$repo = 'D:\deepseek\pn_port'
$build = Join-Path $repo 'build'
$port = 'COM6'
$esptool = 'D:\Python312\Scripts\esptool.exe'
$py = 'C:\Users\晴天\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe'
$watch = 'D:\deepseek\port\ab\serial_watch.py'
$log = Join-Path $env:TEMP 'boot_verify.bin'

$app = Join-Path $build 'pico_nano.bin'
if (-not (Test-Path $app)) { throw "未找到构建产物: $app（先 idf.py build）" }

"=== 刷机（OTA 布局）==="
& $esptool --chip esp32s31 --port $port -b 460800 --before default-reset --after hard-reset `
    write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m `
    0x2000 (Join-Path $build 'bootloader\bootloader.bin') `
    0x8000 (Join-Path $build 'partition_table\partition-table.bin') `
    0xf000 (Join-Path $build 'ota_data_initial.bin') `
    0x20000 $app | Select-Object -Last 1

Start-Sleep -Seconds 6
"=== 抓日志 20s ==="
& $py $watch --seconds 20 --out $log | Out-Null

$text = Get-Content $log -Raw
$lines = ($text -split "`n") | Where-Object { $_.Trim() } | ForEach-Object { $_.Trim() }

"=== 结果 ==="
"日志行数: $($lines.Count)"
$bad = $lines | Where-Object { $_ -match '(^E \(|panic|abort|assert|rst:0x|boot: Failed|mount failed)' }
if ($bad) {
    "!! 发现问题:"
    $bad | Select-Object -First 8 | ForEach-Object { "   $_" }
} else {
    "未发现错误/重启标志"
}
"--- 最后 6 行 ---"
$lines | Select-Object -Last 6 | ForEach-Object { "  $_" }
if ($lines.Count -eq 0) { "提示: 串口无输出，检查 USB 与端口 $port" }
