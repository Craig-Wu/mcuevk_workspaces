该示例工程由 瑞萨电子-Jingmei Jian 提供，2026 年 12 月 25 日

# 工程概述

该示例工程演示了基于瑞萨 FSP 的 RA8T2 MCU 的 控制增量型 encoder 样例 motor 的一般运转功能 和 EtherCAT 功能，实现直流无刷电机的矢量控制。

如果您没有同步代码库及版本控制的需求，也可以直接下载本目录下的ZIP压缩包，其中包含了文档和代码。

# 支持的开发板/演示板

CPK-RA8T2 开发套件
- 开发套件由 CPKNET-RA8T2 核心板 + CPKEXP-ECSMCB 扩展板组合而成

# 硬件要求

- 1 份 CPK-RA8T2 开发套件：CPKNET -RA8T2
- 1 块 Renesas 低压驱动板：MCI-LV-1
- 1 个 24V 便携电源（ 3A 以上输出）
- 1 台 24V 可驱动的直流无刷电机 + 增量型 encoder

   电机购买链接：https://item.taobao.com/item.htm?app=chrome&bxsign=scdHunNmmHLGoj4BCIcon_iLaf5CHDsXpGwUcq5xrvjKlh8-WDbm-UpzuTSZ1J_UlDXmdMA3TSyC7XjHEJwgL8M2X5QHBlfdRyt1GDS-X4J915ZAVWxyU5MrHLxf0lHpJbr&cpp=1&h5_spm=a-tb-item.b-tb-item&id=569923782226&share_crt_v=1&shareurl=true&short_name=h.jCJJxcQ81OIz7od&sp_tk=STFoSDZKV3JpaVU%3D&spm=a2159r.13376460.0.0&tbSocialPopKey=shareItem&tk=I1hH6JWriiU&un=7616405639785e6f90a08fbf6c1fdbe3&un_site=0&ut_sk=1.YpwpswV9HqADACfsdL943wf3_21380790_1798178690430
   
   联轴器（5mm-6mm）购买链接：https://item.taobao.com/item.htm?app=chrome&bxsign=scdCffU9H1-reisRXRWDsIt2jOdI8oKqb5ZrJg41TVbZ6Ad_OLBf-kUHLnm6gRoU2L4xepH4CEYdvqsVy6gVVLyLaWJVLUW7xmvN-1AAa6fcxR7YMc1z2-m0OaCjTFU_gny&cpp=1&h5_spm=a-tb-item.b-tb-item&id=17270529753&share_crt_v=1&shareurl=true&short_name=h.jzRnw1L76eenatp&sp_tk=c3NVdTZKV0pESmI%3D&spm=a2159r.13376460.0.0&tbSocialPopKey=shareItem&tk=ssUu6JWJDJb&un=7616405639785e6f90a08fbf6c1fdbe3&un_site=0&ut_sk=1.YpwpswV9HqADACfsdL943wf3_21380790_1798178690430
   
   编码器（1800脉冲）购买链接：https://item.taobao.com/item.htm?app=chrome&bxsign=scdK9cnjNsjN_fMhW7NKEHibLAiLp_crMyGopfSvA2N09wg0sWKUwk5-f3ekkJRY_vhlxvSbz61hlmILbIIfAhzZdYv1mk5K3-t-UcbgOeHKEA3MflF_FaHDqnR2u3ke4LF&cpp=1&h5_spm=a-tb-item.b-tb-item&id=16318576066&share_crt_v=1&shareurl=true&short_name=h.jyx7u66M8iuVIVr&sp_tk=SHlmaTZKV3FGcEI%3D&spm=a2159r.13376460.0.0&tbSocialPopKey=shareItem&tk=Hyfi6JWqFpB&un=7616405639785e6f90a08fbf6c1fdbe3&un_site=0&ut_sk=1.YpwpswV9HqADACfsdL943wf3_21380790_1798178690430

- 1 根 USB Type A->Type C 或 Type-C->Type-C 线（支持 Type-C 2.0 即可）
- 1 根网线
- 1 台安装了 Twincat 的工控机

# 硬件连接

- 将 CPKNET -RA8T2 的 CN1、CN2 与低压驱动板 MCI-LV-1 相应接口（参照图例）相连接
- 将 24V 可驱动直流无刷电机联接到低压驱动板 CN2 （请按旁边丝印 U, V, W 线序提示联接）
- 将编码器线束联接到低压驱动板 CN5 （5V 接 CN5.2, GND 接 CN5.10, A 相接 CN5.6, B 相接 CN5.8）
- 通过 USB Type-C 线连接调试电脑和 CPKNET -RA8T2 板上的 USB 调试端口
- 网线连接开发板的 ETH0 和 Twincat 工控机
- 用 24V 便携电源为低压驱动板 MCI-LV-1 供电（可使用 J1 圆接头，或者 CN1.1 接高电平， CN1.2 接低电平）

![hardware_connect](images/hardware_connect.png)

# 硬件设置注意事项

- 请最后再联接电源，务必确认连接无误后，再供电
- 样例程序的主要运行参数： CPU0 - 600MHz, CPU1 - 不使用, ICLK 200MHz
- 该运行参数是模拟 Tj=125 摄氏度规格的 RA8T2 MCU，核心板上实装的 RA8T2 MCU 为 Tj=95 摄氏度规格的产品，可支持的最快运行速度为 1G/250M/250M。您可以根据您的目标使用环境进行调整


# 软件开发环境

- FSP 版本：FSP 6.5.0
- 集成开发环境和编译器：e2studio 2026-04 + LLVM v21.1.1

# 第三方软件
无

#### 示例工程详细的配置和使用方法，请参考下面的说明文件
[cpk_ra8t2_BLDC_encd_foc](cpk_ra8t2_BLDC_encd_foc.md)


