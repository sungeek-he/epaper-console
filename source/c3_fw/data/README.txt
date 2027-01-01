本目录用于 PlatformIO 的 buildfs/uploadfs（LittleFS 镜像）。
不要把你自己的 wifi.cfg / weather.cfg 提交到公开仓库。
新板建议直接烧写 release/firmware/esp32s3_16mb/merged_full_16MB.bin，首次开机用热点配网，无需手动准备数据文件。
weather.cfg 真实格式为两行：第 1 行 API Key，第 2 行城市名（文件名必须去掉 .example）。
