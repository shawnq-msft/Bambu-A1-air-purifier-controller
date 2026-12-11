# 打印件

- `print/*front*.stl`：前壳 R11.10；`front/front.scad` 与同目录 `source/` 是可编辑源。
- `print/*back*.stl`：后壳 R11.8；`back/rear.scad` 是源。
- `print/*TPU*.stl`：R11.12 平放护线套；`boot/r11_12.scad` 与其 include 为源。用 TPU 95A HF；STL 保持背脊贴床、开缝朝上，禁用自动朝向。既有 A1 / 0.4 mm 数字切片采用 0.08 mm 层高、仅颈部局部支撑；去支撑后先用实际线缆和壳体断电试配。不要据此推断电气绝缘、抗拉、耐温或长期机械寿命。
