#!/usr/bin/env python3
# encoding: utf-8
"""
键盘遥操作控制节点 - 用于通过键盘控制机器人运动
Keyboard Teleoperation Control Node - For controlling robot movement via keyboard

主要功能：
1. 监听键盘输入（WASD控制方向）
2. 根据按键生成速度指令
3. 通过ROS2发布Twist消息到控制器

C++转换注意事项：
- Python的rclpy需要替换为C++的rclcpp
- Python的geometry_msgs.msg.Twist需要替换为C++的geometry_msgs::msg::Twist
- 键盘输入处理需要跨平台兼容（Linux/Windows）
- 注意内存管理和异常处理
"""

import math
import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist

import sys, select, os
if os.name == 'nt':
  import msvcrt, time
else:
  import tty, termios

# 终端设置保存（仅Linux/Mac）
# Terminal settings preservation (Linux/Mac only)
if os.name != 'nt':
    settings = termios.tcgetattr(sys.stdin)

# 机器人类型配置（从环境变量获取）
# Robot type configuration (from environment variable)
machine_type = os.environ.get('MACHINE_TYPE')

# 速度参数配置
# Velocity parameter configuration
if machine_type != 'JetRover_Acker':
    # 默认机器人类型：麦轮/差速机器人
    # Default robot type: Mecanum/Differential drive robot
    LIN_VEL = 0.2      # 线速度 (m/s) - Linear velocity
    ANG_VEL = 0.5      # 角速度 (rad/s) - Angular velocity
else:
    # Ackermann转向机器人（前轮转向）
    # Ackermann steering robot (front wheel steering)
    LIN_VEL = 0.2
    # 计算Ackermann转向的角速度（基于转向几何）
    # Calculate angular velocity for Ackermann steering (based on steering geometry)
    ANG_VEL = LIN_VEL/(0.213/math.tan(0.628))

# 用户界面提示信息
# User interface prompt message
msg = """
Control Your Robot!
---------------------------
Moving around:
        w
   a    s    d
CTRL-C to quit
"""

def getKey(settings):
    """
    获取键盘按键（非阻塞）
    Get keyboard key (non-blocking)
    
    参数:
    - settings: 终端设置（仅Linux/Mac）
    
    返回:
    - 按下的键字符，空字符串表示无按键
    
    C++转换提示：
    - Linux: 使用termios.h和select()系统调用
    - Windows: 使用conio.h的_kbhit()和_getch()
    - 需要处理字符编码（UTF-8/ASCII）
    """
    if os.name == 'nt':
        # Windows平台键盘输入处理
        # Windows platform keyboard input handling
        timeout = 0.1
        startTime = time.time()  # 修复：使用time.time()而不是rospy.get_time()
        while True:
            if msvcrt.kbhit():
                if sys.version_info[0] >= 3:
                    return msvcrt.getch().decode()
                else:
                    return msvcrt.getch()
            elif time.time() - startTime > timeout:
                return ''

    # Linux/Mac平台键盘输入处理
    # Linux/Mac platform keyboard input handling
    tty.setraw(sys.stdin.fileno())
    rlist, _, _ = select.select([sys.stdin], [], [], 0.1)
    if rlist:
        key = sys.stdin.read(1)
    else:
        key = ''

    termios.tcsetattr(sys.stdin, termios.TCSADRAIN, settings)
    return key

class TeleopControl(Node):
    """
    遥操作控制节点类
    Teleoperation Control Node Class
    
    C++对应结构：
    class TeleopControl : public rclcpp::Node {
    private:
        rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_vel_pub_;
        // 其他成员变量...
    public:
        TeleopControl(const std::string& node_name);
        void runControlLoop();
    };
    """
    def __init__(self, name):
        """
        节点初始化
        Node initialization
        
        C++转换对应：
        TeleopControl::TeleopControl(const std::string& node_name) 
            : Node(node_name) {
            // 初始化代码
        }
        """
        rclpy.init()
        super().__init__(name)

        # 创建Twist消息发布器，话题名：controller/cmd_vel，队列大小：1
        # Create Twist message publisher, topic: controller/cmd_vel, queue size: 1
        self.cmd_vel = self.create_publisher(Twist, "controller/cmd_vel", 1)

        # 控制变量初始化
        # Control variables initialization
        control_linear_vel = 0.0      # 当前线速度 - Current linear velocity
        control_angular_vel = 0.0     # 当前角速度 - Current angular velocity
        last_x = 0                    # 上一次发布的线速度 - Last published linear velocity
        last_z = 0                    # 上一次发布的角速度 - Last published angular velocity
        count = 0                     # 空闲计数（用于Ackermann机器人自动停止）- Idle count (for Ackermann robot auto-stop)

        try:
            print(msg)
            # 主控制循环
            # Main control loop
            while rclpy.ok():
                # 获取键盘输入
                # Get keyboard input
                key = getKey(settings)
                
                # 根据机器人类型处理按键
                # Process keys based on robot type
                if machine_type != 'JetRover_Acker':
                    # 麦轮/差速机器人控制逻辑
                    # Mecanum/Differential drive robot control logic
                    if key == 'w':
                        control_linear_vel = LIN_VEL
                    elif key == 'a':
                        control_angular_vel = ANG_VEL
                        control_linear_vel = 0.0
                    elif key == 'd':
                        control_angular_vel = -ANG_VEL
                        control_linear_vel = 0.0
                    elif key == 's':
                        control_linear_vel = -LIN_VEL
                    elif key == '':
                        # 无按键时停止旋转
                        # Stop rotation when no key pressed
                        control_angular_vel = 0.0
                    else:
                        if (key == '\x03'):  # CTRL-C
                            break
                else:
                    # Ackermann机器人控制逻辑
                    # Ackermann robot control logic
                    if key == 'w':
                        count = 0
                        control_linear_vel = LIN_VEL
                    elif key == 'a':
                        count = 0
                        control_angular_vel = ANG_VEL
                    elif key == 'd':
                        count = 0
                        control_angular_vel = -ANG_VEL
                    elif key == 's':
                        count = 0
                        control_linear_vel = -LIN_VEL
                    elif key == '':
                        # 空闲计数，超过阈值后自动停止
                        # Idle counting, auto-stop after threshold
                        count += 1
                        if count > 5:
                            count = 0
                            if control_angular_vel != 0:
                                control_angular_vel = 0.0
                                control_linear_vel = 0.0
                    else:
                        count = 0
                        if (key == '\x03'):  # CTRL-C
                            break
                
                # 创建Twist消息
                # Create Twist message
                twist = Twist()
                
                # 设置线速度（只有x方向，y和z为0）
                # Set linear velocity (only x direction, y and z are 0)
                twist.linear.x = control_linear_vel
                twist.linear.y = 0.0
                twist.linear.z = 0.0
                
                # 设置角速度（只有z方向，x和y为0）
                # Set angular velocity (only z direction, x and y are 0)
                twist.angular.x = 0.0
                twist.angular.y = 0.0
                twist.angular.z = control_angular_vel
                
                # 优化：只在速度变化时或角速度不为0时发布消息
                # Optimization: Only publish when velocity changes or angular velocity is non-zero
                if last_x != control_linear_vel or last_z != control_angular_vel or control_angular_vel != 0:
                    self.cmd_vel.publish(twist)
                
                # 更新上一次的速度值
                # Update last velocity values
                last_x = control_linear_vel
                last_z = control_angular_vel
                
        except BaseException as e:
            print(e)
            
        finally:
            # 确保退出时发送停止指令
            # Ensure stop command is sent when exiting
            twist = Twist()
            twist.linear.x = 0.0
            twist.linear.y = 0.0
            twist.linear.z = 0.0
            twist.angular.x = 0.0
            twist.angular.y = 0.0
            twist.angular.z = 0.0
            self.cmd_vel.publish(twist)

        # 恢复终端设置（仅Linux/Mac）
        # Restore terminal settings (Linux/Mac only)
        if os.name != 'nt':
            termios.tcsetattr(sys.stdin, termios.TCSADRAIN, settings)

def main():
    """
    主函数 - 创建并运行遥操作控制节点
    Main function - Create and run teleoperation control node
    
    C++转换对应：
    int main(int argc, char** argv) {
        rclcpp::init(argc, argv);
        auto node = std::make_shared<TeleopControl>("teleop_control");
        rclcpp::spin(node);
        rclcpp::shutdown();
        return 0;
    }
    """
    node = TeleopControl('teleop_control')
    rclpy.spin(node)  # 循环等待ROS2退出 - Loop and wait for ROS2 to exit

if __name__ == "__main__":
    main()
