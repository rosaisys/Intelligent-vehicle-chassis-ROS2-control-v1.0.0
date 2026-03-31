# Speed Publisher 架构文档

## 概述

`speed_publisher.cpp` 是一个ROS2节点，用于通过键盘控制智能车运动。它支持差速驱动和阿克曼转向两种机器人类型，提供平滑的速度控制和紧急停止功能。

## 主要组件

### 1. KeyboardInput 类（单例模式）

**功能**：提供跨平台（Windows/Linux/Mac）的非阻塞键盘输入检测。

**关键特性**：

- RAII资源管理，自动恢复终端设置
- 信号处理，确保异常退出时恢复终端
- 线程安全保护

**主要方法**：

- `getKey()`: 非阻塞获取按键输入
- `restoreTerminal()`: 恢复终端设置

### 2. SpeedPublisher 类（ROS2节点）

**继承**：`rclcpp::Node`

**功能**：发布速度指令到 `/cmd_vel` 话题，处理键盘输入并控制机器人运动。

**关键特性**：

- 支持两种机器人类型：差速驱动（默认）和阿克曼转向
- 速度平滑处理，避免突变
- 紧急停止功能
- 自动配置速度参数

**主要方法**：

- `runControlLoop()`: 主控制循环
- `processKeyInput()`: 处理键盘输入
- `smoothVelocity()`: 速度平滑处理
- `publishVelocityIfChanged()`: 条件发布速度指令

## 架构流程

```mermaid
graph TD
    A["主函数 main()"] --> B["初始化ROS2"]
    B --> C["创建SpeedPublisher节点"]
    C --> D["启动控制线程"]
    D --> E["runControlLoop()"]
    E --> F["检测键盘输入"]
    F --> G["处理输入并更新目标速度"]
    G --> H["速度平滑处理"]
    H --> I["发布速度指令"]
    I --> J["循环等待"]
    J --> E
    E --> K["退出条件检查"]
    K --> L["平滑停止"]
    L --> M["发布停止指令"]
```

## 关键参数配置

### 基础速度参数

- `DEFAULT_LINEAR_VELOCITY`: 默认线速度 (0.2 m/s)
- `DEFAULT_ANGULAR_VELOCITY`: 默认角速度 (0.5 rad/s)

### 响应参数（超快响应配置）

- `ACCELERATION_LIMIT`: 线加速度限制 (2.5 m/s²)
- `ANGULAR_ACCELERATION_LIMIT`: 角加速度限制 (4.0 rad/s²)
- `STOP_THRESHOLD_LINEAR`: 线速度停止阈值 (0.002)
- `STOP_THRESHOLD_ANGULAR`: 角速度停止阈值 (0.005)
- `PUBLISH_THRESHOLD_LINEAR`: 线速度发布阈值 (0.0001)
- `PUBLISH_THRESHOLD_ANGULAR`: 角速度发布阈值 (0.0002)

### 控制参数

- `CONTROL_FREQUENCY`: 控制频率 (100 Hz)
- `CONTROL_PERIOD_MS`: 控制周期 (10 ms)
- `CONTROL_DT`: 时间步长 (0.01 s)

### 键盘检测参数

- `KEYBOARD_TIMEOUT_US`: 键盘检测超时 (50000 μs)
- `IDLE_COUNT_THRESHOLD`: 空闲计数阈值 (5)

## 机器人类型配置

### 差速驱动机器人

- 环境变量: `MACHINE_TYPE` 为空或非"JetRover_Acker"
- 控制逻辑: W/S控制前进后退，A/D控制旋转

### 阿克曼转向机器人

- 环境变量: `MACHINE_TYPE=JetRover_Acker`
- 控制逻辑: W/S控制前进后退，A/D控制转向角度

## 控制说明

- **W**: 前进
- **S**: 后退
- **A**: 左转
- **D**: 右转
- **空格**: 紧急停止
- **CTRL-C**: 退出程序

## ROS2通信

- **发布话题**: `/cmd_vel` (geometry_msgs::msg::Twist)
- **QoS**: 队列深度 10
- **消息类型**: Twist (linear.x, angular.z)

## 线程模型

- **主线程**: ROS2 spin，处理回调
- **控制线程**: 键盘检测和速度控制循环
- **信号处理**: 异步信号处理，确保资源清理

## 异常处理

- 捕获std::exception，记录错误日志
- 信号处理 (SIGINT, SIGTERM, SIGSEGV, SIGABRT)
- 自动恢复终端设置
- 平滑停止确保安全退出
