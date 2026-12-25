**该示例工程由 李昌壕 提供，2026年12月17日**

### 工程概述

- 该示例工程演示了基于瑞萨 FSP ，在 RA8P1 MCU CPU0 （Cortex-M85）上运行 LVGL Benchmark，使用 D/AVE 2D 作为渲染后端，画面由 HDMI 输出到通用显示器，分辨率 800x480，并可选择由 USB 鼠标作为输入。

### 支持的开发板 / 演示板：

- CPKCOR-RA8P1 核心板 with CPKEXP-EK8x2 扩展板
  
### 硬件要求：

- 1 块 Renesas RA8 开发板：CPKCOR-RA8P1
- 1 块 CPKEXP-EK8x2 扩展板
- 1 根 USB Type A->Type C 或 Type-C->Type C 线 （支持 Type-C 2.0 即可）
- 1 根 HDMI 线缆
- 1 根 USB OTG 线
- 1 个 USB 鼠标

### 硬件连接：

- 调试主机通过 USB Type-C 线连接 CPKCOR-RA8P1 板上的 USB 调试端口JDBG。
- 使用 HDMI 线连接扩展板和显示器的 HDMI 接口
- USB 鼠标通过 OTG 线连接到核心板上的 JUSB

### 硬件设置注意事项：

- 样例程序的主要运行参数： CPU0 - 1GHz, CPU1 - 不使用, NPU - 不使用，ICLK 250MHz
- 该运行参数是核心板实装的 RA8P1 MCU （Tj=95 摄氏度规格）可支持的最快运行速度，如果您的目标应用会使用其他温度规格的 MCU，请进行对应调整。

### 软件开发环境：

- FSP版本
  - FSP 6.6.0
- 集成开发环境和编译器：
  - e2studio v2026-07 + LLVM v22.1.0

**详细的样例程序配置和使用，请参考下面的说明文件。**

[lvgl_benchmark_hdmi_2drw 测试工程使用说明](lvgl_benchmark_hdmi_2drw_cpkcor_ra8p1_ep_readme.adoc)
