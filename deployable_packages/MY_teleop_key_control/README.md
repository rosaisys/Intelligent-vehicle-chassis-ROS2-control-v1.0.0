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
