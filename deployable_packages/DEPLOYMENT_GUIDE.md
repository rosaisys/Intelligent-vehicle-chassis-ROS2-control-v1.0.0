# Myself_WS 部署指南

## 概述

本文档提供了将 `Myself_WS` 中的ROS2包部署到其他工作空间的完整指南。通过本指南，您可以轻松地将代码分享给他人，让他人能够快速构建和运行您的ROS2节点。

## 部署包结构

```
deployable_packages/                    # 可部署包目录
├── my_teleop_key_control/             # 键盘遥操作控制包（C++）
│   ├── CMakeLists.txt                 # C++构建配置
│   ├── package.xml                    # ROS2包定义
│   ├── LICENSE                        # 许可证文件
│   ├── include/                       # 头文件目录
│   ├── src/                          # 源代码目录
│   └── README.md                     # 包使用说明
├── smart_car_core_demo/               # 智能车核心演示包（C++）
│   ├── CMakeLists.txt                 # C++构建配置
│   ├── package.xml                    # ROS2包定义
│   ├── LICENSE                        # 许可证文件
│   ├── config/                        # 配置文件目录
│   ├── launch/                        # 启动文件目录
│   ├── src/                          # 源代码目录
│   ├── test/                         # 测试文件目录
│   └── README.md                     # 包使用说明
├── ros_robot_controller_msgs/         # 机器人控制器消息包（C++）
│   ├── CMakeLists.txt                 # C++构建配置
│   ├── package.xml                    # ROS2包定义
│   ├── msg/                          # 消息定义目录
│   ├── srv/                          # 服务定义目录
│   └── README.md                     # 包使用说明
├── ros_robot_controller/              # 机器人控制器包（Python）
│   ├── package.xml                    # ROS2包定义
│   ├── setup.cfg                      # Python包配置
│   ├── setup.py                       # Python安装脚本
│   ├── launch/                        # 启动文件目录
│   ├── scripts/                       # 脚本目录
│   ├── ros_robot_controller_example/  # 示例代码目录
│   └── README.md                     # 包使用说明
├── documentation/                     # 文档目录
│   ├── teleop_key_control_cpp_conversion.md    # C++转换文档
│   └── speed_publisher_optimization_summary.md # 优化总结文档
├── prepare_for_deployment.sh          # 部署准备脚本
└── DEPLOYMENT_GUIDE.md               # 本部署指南
```

## 快速开始

### 步骤1：获取部署包
将整个 `deployable_packages` 目录复制到您的系统中。

### 步骤2：集成到ROS2工作空间
```bash
# 1. 进入您的ROS2工作空间
cd /path/to/your/ros2_ws

# 2. 将包复制到src目录（注意包名大小写）
cp -r /path/to/deployable_packages/my_teleop_key_control src/
cp -r /path/to/deployable_packages/smart_car_core_demo src/
cp -r /path/to/deployable_packages/ros_robot_controller_msgs src/
cp -r /path/to/deployable_packages/ros_robot_controller src/

# 3. 查看复制的包
ls src/
# 应该看到: my_teleop_key_control/ smart_car_core_demo/ ros_robot_controller_msgs/ ros_robot_controller/
```

### 步骤3：构建包
```bash
# 构建所有包（注意构建顺序）
colcon build

# 或按顺序构建特定包
# 1. 先构建消息包（依赖其他包）
colcon build --packages-select ros_robot_controller_msgs

# 2. 构建其他包
colcon build --packages-select my_teleop_key_control
colcon build --packages-select smart_car_core_demo
colcon build --packages-select ros_robot_controller

# 注意：my_teleop_key_control 包名是小写（与package.xml一致）
```

### 步骤4：设置环境
```bash
source install/setup.bash
```

## 包详细说明

### 1. MY_teleop_key_control 包

#### 功能描述
- 键盘遥操作控制节点
- 支持WASD键控制机器人运动
- 跨平台兼容（Linux/Windows/macOS）
- 支持差速驱动和阿克曼转向两种机器人类型

#### 环境变量配置
```bash
# 设置机器人名称（可选）
export HOST=your_robot_name

# 设置机器类型（可选）
export MACHINE_TYPE=JetRover_Acker  # 阿克曼转向机器人
# 留空则使用默认差速驱动
```

#### 运行节点
```bash
ros2 run MY_teleop_key_control teleop_key_control
```

#### 控制说明
```
移动方向：
        w (前进)
   a (左转)   s (后退)   d (右转)
CTRL-C 退出
```

### 2. smart_car_core_demo 包

#### 包含节点
1. **speed_publisher** - 速度发布节点
   - 功能：通过键盘控制智能车，发布速度指令
   - 话题：`/cmd_vel` (geometry_msgs/msg/Twist)

2. **speed_subscriber** - 速度订阅节点
   - 功能：订阅并显示速度指令
   - 话题：`/cmd_vel` (geometry_msgs/msg/Twist)

#### 运行节点
```bash
# 运行速度发布节点（键盘控制）
ros2 run smart_car_core_demo speed_publisher

# 运行速度订阅节点（监控速度）
ros2 run smart_car_core_demo speed_subscriber
```

### 3. ros_robot_controller_msgs 包

#### 功能描述
- 机器人控制器自定义消息定义包
- 包含电机、舵机、外设等控制消息
- 提供硬件状态监控和服务定义

#### 消息类型
- **电机控制**：MotorState, MotorsState
- **舵机控制**：BusServoState, PWMServoState, ServoPosition
- **外设状态**：ButtonState, BuzzerState, LedState, OLEDState
- **遥控器**：Sbus（SBUS协议数据）

#### 服务类型
- **GetBusServoState.srv** - 获取总线舵机状态
- **GetPWMServoState.srv** - 获取PWM舵机状态

#### 构建说明
```bash
# 此包必须在依赖它的包之前构建
colcon build --packages-select ros_robot_controller_msgs
```

### 4. ros_robot_controller 包

#### 功能描述
- 机器人控制器Python实现包
- 提供机器人硬件控制功能
- 支持电机、舵机、外设等控制

#### 包含节点
1. **ros_robot_controller_node** - 主控制节点
   - 硬件控制主节点
   - 发布硬件状态
   - 订阅控制命令

2. **SDK模块** - Python控制API
   - 提供硬件控制Python接口
   - 支持直接硬件操作

#### 运行节点
```bash
# 启动机器人控制器
ros2 launch ros_robot_controller ros_robot_controller.launch.py

# 或直接运行节点
ros2 run ros_robot_controller ros_robot_controller_node
```

#### Python API使用
```python
from ros_robot_controller.ros_robot_controller_example import ROS2RobotController

controller = ROS2RobotController()
controller.set_motor_speed(motor_id=1, speed=100)
controller.set_servo_position(servo_id=1, position=500)
```

## 高级配置

### 自定义话题名称
如果需要修改话题名称，可以编辑以下文件：

1. **my_teleop_key_control**:
   - 文件：`src/peripherals/peripherals/peripherals.cpp`
   - 查找：`"controller/cmd_vel"` 并修改为所需话题

2. **smart_car_core_demo**:
   - 文件：`src/smart_car_core_demo/speed_publisher.cpp`
   - 查找：`"cmd_vel"` 并修改为所需话题

3. **ros_robot_controller**:
   - 文件：`ros_robot_controller_example/ros_robot_controller_node.py`
   - 查找相关话题定义并修改

### 调整速度参数
在 `smart_car_core_demo` 包中，可以调整默认速度：

1. 线速度：修改 `linear_velocity_` 变量（默认0.2 m/s）
2. 角速度：修改 `angular_velocity_` 变量（默认0.5 rad/s）

### 硬件配置
在 `ros_robot_controller` 包中，可以调整硬件参数：

1. **串口配置**：修改SDK中的串口设置
2. **设备地址**：调整电机、舵机设备地址
3. **控制参数**：PID参数、速度限制等

## 故障排除

### 常见问题

#### 问题1：构建失败，缺少依赖
**症状**：
```
CMake Error at CMakeLists.txt:XX (find_package):
  Could not find a package configuration file provided by "XXX"
```

**解决方案**：
```bash
# 安装缺失的ROS2包
sudo apt install ros-$ROS_DISTRO-xxx

# 或手动声明依赖（不推荐）
# 编辑package.xml，注释掉缺失的依赖
```

#### 问题2：键盘输入无响应
**症状**：按WASD键没有反应

**解决方案**：
1. 确保在终端窗口中运行程序
2. 检查终端是否有焦点
3. 尝试在其他终端中运行
4. Linux系统可能需要权限：`sudo chmod +r /dev/input/event*`

#### 问题3：话题无法通信
**症状**：节点启动但话题没有数据

**解决方案**：
```bash
# 1. 检查话题列表
ros2 topic list

# 2. 监听话题数据
ros2 topic echo /cmd_vel

# 3. 检查节点连接
ros2 node list
ros2 node info /node_name
```

### 调试技巧

1. **查看日志**：
   ```bash
   # 设置日志级别
   export RCUTILS_CONSOLE_OUTPUT_FORMAT='[{severity} {time}] [{name}]: {message}'
   export RCUTILS_LOGGING_SEVERITY=INFO
   ```

2. **使用RViz可视化**：
   ```bash
   ros2 run rviz2 rviz2
   # 添加TF和RobotModel显示
   ```

3. **录制和回放数据**：
   ```bash
   # 录制话题数据
   ros2 bag record /cmd_vel
   
   # 回放数据
   ros2 bag play rosbag2_YYYY_MM_DD-HH_MM_SS
   ```

## 扩展开发

### 添加新功能
1. **创建新节点**：在 `src/` 目录中添加新的.cpp文件
2. **更新CMakeLists.txt**：添加新的可执行目标
3. **更新package.xml**：添加新的依赖（如果需要）
4. **创建启动文件**：在 `launch/` 目录中添加.launch.py文件

### 代码规范
- 使用C++17标准
- 遵循ROS2命名约定
- 添加中文注释说明关键逻辑
- 使用智能指针管理资源

### 测试建议
1. **单元测试**：使用gtest框架
2. **集成测试**：测试节点间通信
3. **系统测试**：完整功能测试

## 版本管理

### 版本号规范
使用语义化版本号：`主版本.次版本.修订版本`
- 主版本：不兼容的API修改
- 次版本：向下兼容的功能性新增
- 修订版本：向下兼容的问题修正

### 更新日志
每次更新应记录：
1. 新增功能
2. 修复的问题
3. 不兼容的变更
4. 依赖更新

## 支持与反馈

### 文档资源
1. **包内文档**：每个包的README.md文件
2. **详细文档**：documentation/目录中的文档
3. **代码注释**：源代码中的中文注释

### 获取帮助
1. 查看本文档的故障排除部分
2. 阅读包内的README.md文件
3. 查看ROS2官方文档：https://docs.ros.org/

### 反馈渠道
如有问题或建议，请提供：
1. ROS2版本信息：`ros2 version`
2. 操作系统信息：`lsb_release -a`
3. 错误日志和终端输出
4. 复现步骤

## 许可证

本部署包中的代码遵循各自包内的LICENSE文件规定。请在使用前阅读并遵守相关许可证条款。

---
**文档版本**: 1.0  
**最后更新**: 2026年3月28日  
**适用ROS2版本**: Humble 或更高版本  
**测试环境**: Ubuntu 22.04 + ROS2 Humble
