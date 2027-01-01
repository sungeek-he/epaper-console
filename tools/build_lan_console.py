# -*- coding: utf-8 -*-
"""把 tools/lan_console.html 嵌入为固件内置局域网控制台头文件（PROGMEM 字符串，由 /console 分块发送）。

同时生成两份（仅设备型号文案不同，其余内容完全一致）：
  - s3_fw/src/lan_console.h : ESP32-S3 版
  - c3_fw/src/lan_console.h : ESP32-C3 版（把页面里的 ESP32S3 替换为 ESP32C3）

用法（项目根目录）:
    python tools/build_lan_console.py
修改 tools/lan_console.html 后重新运行本脚本，再分别编译/烧录 S3 与 C3 固件即可。
"""
import io
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'tools', 'lan_console.html')

TARGETS = [
    ('ESP32S3', os.path.join(ROOT, 's3_fw', 'src', 'lan_console.h')),
    ('ESP32C3', os.path.join(ROOT, 'c3_fw', 'src', 'lan_console.h')),
]

html = io.open(SRC, encoding='utf-8').read()
assert 'LANCON_HTML_END' not in html
for model, dst in TARGETS:
    page = html.replace('ESP32S3', model) if model != 'ESP32S3' else html
    out = (
        '// 自动生成，请勿手改：由 tools/build_lan_console.py 从 tools/lan_console.html 生成\n'
        '#pragma once\n'
        '#include <Arduino.h>\n'
        'static const char LAN_CONSOLE_HTML[] PROGMEM = R"LANCON_HTML_END(' + page + ')LANCON_HTML_END";\n'
        'static const size_t LAN_CONSOLE_HTML_LEN = sizeof(LAN_CONSOLE_HTML) - 1;\n'
    )
    with io.open(dst, 'w', encoding='utf-8', newline='\n') as f:
        f.write(out)
    print('generated %s (%d chars html, %d bytes header)' % (dst, len(page), len(out.encode('utf-8'))))
