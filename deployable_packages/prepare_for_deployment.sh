#!/bin/bash
# Myself_WS 部署准备脚本
# 此脚本用于将 Myself_WS 中的包提取为独立可部署的ROS2包

echo "============================================="
echo "      Myself_WS 部署包准备脚本"
echo "============================================="

# 检查是否在正确的目录中运行
# 脚本应该在 /home/ros2user/ros2_ws/deployable_packages 目录中运行
# 直接在当前目录工作，不创建嵌套目录

echo "当前工作目录: $(pwd)"
echo ""

echo ""
echo "步骤1: 清理旧部署文件..."
rm -rf MY_teleop_key_control smart_car_core_demo ros_robot_controller_msgs ros_robot_controller documentation

echo ""
echo "步骤2: 复制 MY_teleop_key_control 包..."
if [ -d "../src/Myself_WS/src/MY_teleop_key_control" ]; then
    cp -r ../src/Myself_WS/src/MY_teleop_key_control .
    echo "  ✓ MY_teleop_key_control 包已复制"
else
    echo "  ✗ 错误: MY_teleop_key_control 包未找到"
    exit 1
fi

echo ""
echo "步骤3: 复制 smart_car_core_demo 包..."
if [ -d "../src/Myself_WS/src/ros2_core_examples/smart_car_core_demo" ]; then
    cp -r ../src/Myself_WS/src/ros2_core_examples/smart_car_core_demo .
    echo "  ✓ smart_car_core_demo 包已复制"
else
    echo "  ✗ 错误: smart_car_core_demo 包未找到"
    exit 1
fi

echo ""
echo "步骤4: 复制 ros_robot_controller_msgs 包..."
if [ -d "../src/Myself_WS/src/ros2_core_examples/src/ros_robot_controller_msgs" ]; then
    cp -r ../src/Myself_WS/src/ros2_core_examples/src/ros_robot_controller_msgs .
    echo "  ✓ ros_robot_controller_msgs 包已复制"
else
    echo "  ✗ 错误: ros_robot_controller_msgs 包未找到"
    exit 1
fi

echo ""
echo "步骤5: 复制 ros_robot_controller 包..."
if [ -d "../src/Myself_WS/src/ros2_core_examples/src/ros_robot_controller" ]; then
    cp -r ../src/Myself_WS/src/ros2_core_examples/src/ros_robot_controller .
    echo "  ✓ ros_robot_controller 包已复制"
else
    echo "  ✗ 错误: ros_robot_controller 包未找到"
    exit 1
fi

echo ""
echo "步骤6: 复制文档文件..."
mkdir -p documentation
if [ -f "../src/Myself_WS/teleop_key_control_cpp_conversion.md" ]; then
    cp ../src/Myself_WS/teleop_key_control_cpp_conversion.md documentation/
    echo "  ✓ teleop_key_control_cpp_conversion.md 已复制"
fi

if [ -f "../src/Myself_WS/speed_publisher_optimization_summary.md" ]; then
    cp ../src/Myself_WS/speed_publisher_optimization_summary.md documentation/
    echo "  ✓ speed_publisher_optimization_summary.md 已复制"
fi

echo ""
echo "步骤7: 为每个包创建简化的 README.md 文件..."

# 为 MY_teleop_key_control 创建 README
cat > MY_teleop_key_control/README.md << 'EOF'
# MY_teleop_key_control - 键盘遥操作控制包

## 概述
此包是 `teleop_key_control.launch.py` 的C++实现版本，提供键盘控制机器人运动的功能。

## 功能
- 通过WASD键控制机器人运动
- 支持差速驱动和阿克曼转向两种机器人类型
- 跨平台键盘输入支持（Linux/Windows/macOS）
- 实时速度显示

## 构建说明
```bash
# 在ROS2工作空间中
cd /path/to/your/ros2_ws
cp -r MY_teleop_key_control src/
colcon build --packages-select MY_teleop_key_control
source install/setup.bash
```

## 运行说明
```bash
# 设置环境变量（可选）
export HOST=your_robot_name
export MACHINE_TYPE=your_machine_type  # JetRover_Acker 或其他

# 运行节点
ros2 run MY_teleop_key_control teleop_key_control
```

## 控制说明
```
移动方向：
        w (前进)
   a (左转)   s (后退)   d (右转)
CTRL-C 退出
```

## 依赖
- rclcpp
- geometry_msgs
EOF

# 为 smart_car_core_demo 创建 README
cat > smart_car_core_demo/README.md << 'EOF'
# smart_car_core_demo - 智能车核心演示包

## 概述
智能车速度控制演示包，包含速度发布和订阅节点。

## 包含节点
1. **speed_publisher** - 速度发布节点
   - 通过键盘控制智能车运动
   - 发布速度指令到 `/cmd_vel` 话题

2. **speed_subscriber** - 速度订阅节点
   - 订阅 `/cmd_vel` 话题
   - 显示接收到的速度指令

## 构建说明
```bash
# 在ROS2工作空间中
cd /path/to/your/ros2_ws
cp -r smart_car_core_demo src/
colcon build --packages-select smart_car_core_demo
source install/setup.bash
```

## 运行说明
```bash
# 运行速度发布节点
ros2 run smart_car_core_demo speed_publisher

# 运行速度订阅节点
ros2 run smart_car_core_demo speed_subscriber
```

## 环境变量配置
```bash
# 设置机器人类型（可选）
export MACHINE_TYPE=JetRover_Acker  # 阿克曼转向机器人
# 或留空使用默认差速驱动
```

## 依赖
- rclcpp
- geometry_msgs
- std_msgs
- ros_robot_controller_msgs
EOF

echo "  ✓ README.md 文件已创建"

echo ""
echo "步骤8: 设置脚本执行权限..."
# 脚本已经在当前目录，不需要再设置权限

echo ""
echo "============================================="
echo "部署包准备完成！"
echo ""
echo "生成的部署包结构："
echo "当前目录 ($(pwd)):"
echo "├── MY_teleop_key_control/     # 键盘控制包"
echo "├── smart_car_core_demo/       # 智能车演示包"
echo "├── ros_robot_controller_msgs/ # 机器人控制器消息包"
echo "├── ros_robot_controller/      # 机器人控制器包"
echo "├── documentation/             # 文档目录"
echo "└── prepare_for_deployment.sh  # 部署脚本"
echo ""
echo "使用说明："
echo "1. 将当前目录（包含所有包）发送给他人"
echo "2. 他人只需将包复制到其ROS2工作空间的src目录"
echo "3. 运行 colcon build 构建包"
echo "4. 按照README.md说明运行节点"
echo "============================================="
