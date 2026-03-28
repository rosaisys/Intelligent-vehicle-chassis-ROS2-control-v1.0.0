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
