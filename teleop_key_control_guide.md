# 键盘控制小车：从 0 到 1（基于本仓库代码）

这份笔记把“键盘控制小车”的核心代码和数据流整理出来，适合在没有完整环境的电脑上阅读理解，然后再拿到树莓派/车上运行。

## 1. 关键文件入口

- 键盘节点实现：`src/peripherals/peripherals/teleop_key_control.py`
- 启动文件：`src/peripherals/launch/teleop_key_control.launch.py`
- 底盘控制器（接收速度话题）：`src/driver/controller/controller/odom_publisher_node.py`

## 2. 从键盘到电机的数据流

1. `teleop_key_control.py` 读键盘，生成 `Twist` 速度消息。
2. 速度发布到话题 `controller/cmd_vel`。
3. `odom_publisher_node.py` 订阅 `controller/cmd_vel`，按车型将速度转换成电机/舵机指令。

如果你的车是麦轮底盘（`MACHINE_TYPE=JetRover_Mecanum`），控制器会走麦轮分支计算轮速。

## 3. 键盘控制逻辑（简化）

- `w`：前进（`linear.x = +LIN_VEL`）
- `s`：后退（`linear.x = -LIN_VEL`）
- `a`：左转（`angular.z = +ANG_VEL`）
- `d`：右转（`angular.z = -ANG_VEL`）
- 松手：速度归零（Ackermann 车型做了“松手延迟”去抖）

## 4. 代码结构要点（Python）

在 `teleop_key_control.py` 中的关键步骤：

- `getKey()`：读取终端键盘输入（Linux 下用 `termios` + `select`）
- `TeleopControl`：ROS2 节点
- `create_publisher(Twist, "controller/cmd_vel", 1)`：发布速度
- `Twist.linear.x` / `Twist.angular.z`：线速度与角速度

## 5. 对应的 C++ 思路（帮你对齐 C++ 特性）

Python 的类和发布器在 C++ 里这样对齐：

```cpp
class TeleopControl : public rclcpp::Node {
public:
  TeleopControl() : Node("teleop_control") {
    pub_ = create_publisher<geometry_msgs::msg::Twist>("controller/cmd_vel", 1);
  }
  void publish(double v, double w) {
    geometry_msgs::msg::Twist msg;
    msg.linear.x = v;
    msg.angular.z = w;
    pub_->publish(msg);
  }
private:
  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr pub_;
};
```

对照关系：

- `class TeleopControl(Node)` → `class TeleopControl : public rclcpp::Node`
- `create_publisher(Twist, ...)` → `create_publisher<geometry_msgs::msg::Twist>(...)`
- `rclpy.ok()` → `rclcpp::ok()`
- `Twist()` → `geometry_msgs::msg::Twist`

## 6. 车型与参数提示

从你的参数里读取到：

- 车型：`JetRover_Mecanum`
- ROS2：Humble
- 设备：`LIDAR=G4`，`CAMERA=usb_cam`

因此键盘控制走麦轮分支是正确的。

## 7. 进一步可做的事

- 把 `teleop_key_control.py` 复刻为 C++ 版本
- 增加速度档位（慢速/高速）
- 支持 `q/e` 侧移（仅麦轮）

如果你想要下一步，我可以直接在仓库里写一个 C++ 的键盘控制节点并补 launch 文件。
这个键盘控制小车的部分挺有趣，我已经在你这套代码里找到入口，接下来按从0到1的顺序带你过一遍。键盘控制的核心在 `src\peripherals\peripherals\teleop_key_control.py:1`，对应的启动文件在 `src\peripherals\launch\teleop_key_control.launch.py:7`，而底盘真正接收速度指令的是 `src\driver\controller\controller\odom_publisher_node.py:70`。

从0到1的流程可以这样理解：
1. 启动节点：launch 文件把命名空间设成 `robot_name`（默认是环境变量 `HOST`），然后启动 `teleop_key_control` 节点，并用 `xterm -e` 开一个终端窗口显示键盘提示。见 `src\peripherals\launch\teleop_key_control.launch.py:7`。
2. 读键盘：`getKey()` 用终端 raw 模式非阻塞读键（Linux 下用 `termios`/`select`），每 0.1s 返回一个字符或空字符串。见 `src\peripherals\peripherals\teleop_key_control.py:34`。
3. 设定速度：根据 `MACHINE_TYPE` 选择线速度/角速度，Ackermann 车会用几何关系换算角速度。见 `src\peripherals\peripherals\teleop_key_control.py:17`。
4. 键位映射：`w/a/s/d` 对应前进/左转/右转/后退。非 Ackermann 车转向时会把线速度清零；Ackermann 车有一个“松手计数”，防止瞬间抖动。见 `src\peripherals\peripherals\teleop_key_control.py:70`。
5. 发布速度：把 `control_linear_vel` 和 `control_angular_vel` 写入 `geometry_msgs/Twist` 的 `linear.x` 和 `angular.z`，发布到 `controller/cmd_vel`。见 `src\peripherals\peripherals\teleop_key_control.py:114`。
6. 底盘接收：控制器节点订阅 `controller/cmd_vel`，然后按车型（麦轮/履带/Ackermann）把速度转换成电机或舵机命令。见 `src\driver\controller\controller\odom_publisher_node.py:129` 与 `src\driver\controller\controller\odom_publisher_node.py:190`。

你提到 C++ 特性不熟，我用 C++ 对照解释这几个关键点，方便你从 Python 逻辑迁移到 C++ 思维：
- Python 的 `class TeleopControl(Node)` 对应 C++ 的 `class TeleopControl : public rclcpp::Node`。
- `self.create_publisher(Twist, "controller/cmd_vel", 1)` 对应 C++ 的 `create_publisher<geometry_msgs::msg::Twist>("controller/cmd_vel", 1)`。
- Python 里 `rclpy.ok()` 的循环，对应 C++ 的 `rclcpp::ok()`。
- Python 直接构造 `Twist()`，C++ 用 `auto msg = geometry_msgs::msg::Twist();` 并通过 `msg.linear.x = ...` 赋值。

一个最小的 C++ 结构骨架大致是这样：
```cpp
class TeleopControl : public rclcpp::Node {
public:
  TeleopControl() : Node("teleop_control") {
    pub_ = create_publisher<geometry_msgs::msg::Twist>("controller/cmd_vel", 1);
  }
  void publish(double v, double w) {
    geometry_msgs::msg::Twist msg;
    msg.linear.x = v;
    msg.angular.z = w;
    pub_->publish(msg);
  }
private:
  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr pub_;
};
```

补充两点你可能会关心的细节：
- `teleop_key_control.py` 在 Windows 分支里用了 `rospy.get_time()`，但没有引入 `rospy`，在 Windows 上会报错；在树莓派 Linux 上不会走到这条路径。见 `src\peripherals\peripherals\teleop_key_control.py:35`。
- launch 设置了命名空间，所以最终话题可能是 `/<robot_name>/controller/cmd_vel`，你在树莓派上用 `ros2 topic list` 会看到完整名字。见 `src\peripherals\launch\teleop_key_control.launch.py:7`。

如果你希望我继续从这里带你把“键盘控制节点”完整改写成 C++ 版本，或者做一张从键盘到电机的完整数据流图，我可以直接在这份代码里给你做一个对照版。下一步你想选哪一个？
