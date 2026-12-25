# 1. 参考例程概述

该示例工程演示了基于瑞萨 FSP 的 RA8T2 MCU 的 控制增量型 encoder 样例 motor 的一般运转功能 和 EtherCAT 功能，实现直流无刷电机的矢量控制。

# 2. 支持的开发板/演示板
CPK-RA8T2 开发套件
- 开发套件由 CPKNET-RA8T2 核心板 + CPKEXP-ECSMCB 扩展板组合而成

# 3. 硬件要求

- 1 份 CPK-RA8T2 开发套件：CPKNET -RA8T2
- 1 块 Renesas 低压驱动板：MCI-LV-1
- 1 个 24V 便携电源（ 3A 以上输出）
- 1 台 24V 可驱动的直流无刷电机 + 增量型 encoder，
- 1 根 USB Type A->Type C 或 Type-C->Type-C 线（支持 Type-C 2.0 即可）
- 1 根网线
- 1 台安装了 Twincat 的工控机

# 4. 硬件连接

- 将 CPKNET -RA8T2 的 CN1、CN2 与低压驱动板 MCI-LV-1 相应接口（参照图例）相连接
- 将 24V 可驱动直流无刷电机联接到低压驱动板 CN2 （请按旁边丝印 U, V, W 线序提示联接）
- 将编码器线束联接到低压驱动板 CN5 （5V 接 CN5.2, GND 接 CN5.10, A 相接 CN5.6, B 相接 CN5.8）
- 通过 USB Type-C 线连接调试电脑和 CPKNET -RA8T2 板上的 USB 调试端口
- 网线连接开发板的 ETH0 和 Twincat 工控机
- 用 24V 便携电源为低压驱动板 MCI-LV-1 供电（可使用 J1 圆接头，或者 CN1.1 接高电平， CN1.2 接低电平）

![hardware_connect](images/hardware_connect.png)

# 5. TwinCAT3 连接
    5.1 在启动TwinCAT前, 拷贝发布的工程文件夹中的ESI文件 “Renesas EtherCAT RA8T2 CiA402_motor.xml” 到 "/TwinCAT / 3.x / Config / IO/ EtherCAT" 目录
![ESI 文件](images/5.1.png)

    5.2 从Windows 开始菜单选择 [Beckhoff] → [TwinCAT3] → [TwinCAT XAE (VS2013)] 。运行程序后，选择 [FILE] → [New] → [Project] ，并在模板中选择 [TwinCAT XAE Project]来创建一个工程

    5.3 选择方案检索器中→ I / O → Device → [Scan].  选择网卡， [scan for box] 中选择 Yes，弹出 EtherCAT drive add 窗口选择 Cancel， [Activate Free Run] 中选择 Yes

![Scan](images/5.3.1.png)

![Device](images/5.3.2.png)

![boxs](images/5.3.3.png)

![NC](images/5.3.4.png)

![Free Run](images/5.3.5.png)

    5.4 正常情况下，SCAN 完成，会看到扫描出的设备，如果是没有配置过 EEPROM 的RA8T2 板，会显示为  Box 1 (PFFFFF)， 如下图：

![Box1](images/5.4.png)

    5.5 下载 ESI 文件，刷写 EEPROM 的操作请按如下进行
        - 双击[Box 1]。设置屏幕出现
        - 选择 [EtherCAT]
        - 点击[Advanced Setting]按钮
![EEPROM](images/5.5.png)

    5.6 选择[ESC Access] → [EEPROM] → [Hex Editor]，选择 [Download from List]

![Hex](images/5.6.png)

    5.7 选择如图所示文件，烧写过程中，可以观察 Twincat 右下角的菜单中有进度条显示烧写进度

![Progress](images/5.7.png)

    5.8 确认EEPOM 烧写成功后，删除 BOX 1, 并重新Scan (如步骤 5.3)；重新Scan后，会看到 扫描出的设备被更新为Renesas EtherCAT RA8T2 CiA402 2port 

![Rescan](images/5.8.png)

    5.9 更新了ESI文件后, 。重新扫描出现如下图，选择 [NC-Configuration]，点击 OK;  此时Twincat进入Config模式，从站应进入op状态

![NC](images/5.9.1.png)

![OP](images/5.9.2.png)

    如果TWINCAT 中，出现下图中报错，是由于DC模式下，要求Twincat软件使用激活模式，该模式下使用的是twincat的实时内核模式，具有更强的实时性，因此需要切换进入Run模式
    
![err](images/5.9.3.png)

    参考 ETG 官网文档 HowTo_SetUpNetworkConfiguration.pdf 文档设置，在 “SYSTEM” 中创建一个新的 “Tasks”，在新建的 TASK 中创建 Var122 变量，数据类型是 DINT， link to实际位置值或速度值，点击激活，进入 run 模式

![Task](images/tasks.png)

![Task](images/task4.png)

![Run mode](images/5.9.4.png)


# 6. 主站测试
    6.1 csp模式测试

        6.1.1 例程默认是 PP 模式，从设备的 Slots 移除 pp 模式，并添加 csp 模式
![pp](images/6.1.1.png)

        6.1.2 重载设备，切换为 csp 模式

![csp](images/6.1.2.png)

        6.1.3 设置控制字为 128 (十进制)

![control word](images/6.1.3.png)

        6.1.4 确认状态字为 0x1221 (十六进制)

![status word](images/6.1.4.png)

        6.1.5 设置控制字先 7 后15：[Controlword] → [Online] → [7], [15]

![715](images/6.1.5.png)

        6.1.6 确认状态字为 0x1237 (十六进制) 

![1237](images/6.1.6.png)

        6.1.7 在目标位置处，输入一个值来进行位置控制

![Target P](images/6.1.7.png)

        6.1.8 电机开始转动，一定时间后停止，查询实际位置值如下图所示

![P value](images/6.1.8.png)

    6.2 csv模式测试

        6.2.1 在设备的 Slots 添加 csv 模式
        
![csv](images/6.2.1.png)

        6.2.2 重载设备，切换为 csv 模式

        6.2.3 设置控制字为 128 (十进制)

![control word](images/6.2.3.png)

        6.2.4 确认状态字为 0x1221 (十六进制)

![status word](images/6.2.4.png)

        6.2.5 设置控制字先 7 后 15：[Controlword] → [Online] → [7], [15]

![715](images/6.2.5.png)

        6.2.6 确认状态字为 0x1237 (十六进制) 

![1237](images/6.2.6.png)

        6.2.7 在目标速度处，输入一个值来进行速度控制

![Target V](images/6.2.7.png)

        6.2.8 电机开始转动，一定时间后停止，查询实际速度如下图所示

![V value](images/6.2.8.png)
