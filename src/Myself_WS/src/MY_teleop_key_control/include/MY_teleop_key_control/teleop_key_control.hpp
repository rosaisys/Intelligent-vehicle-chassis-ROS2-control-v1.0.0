/**
 * @file teleop_key_control.hpp
 * @brief 遥操作控制节点的头文件
 * 
 * 本文件包含用于键盘遥操作控制的 TeleopControl 类和 KeyboardInput 工具类的声明。
 */

#ifndef MY_TELEOP_KEY_CONTROL__TELEOP_KEY_CONTROL_HPP_
#define MY_TELEOP_KEY_CONTROL__TELEOP_KEY_CONTROL_HPP_

#include <string>
#include <memory>

// ROS2 includes
#include "rclcpp/rclcpp.hpp"
#include "geometry_msgs/msg/twist.hpp"

// Platform-specific includes for keyboard input
#ifdef _WIN32
    #include <conio.h>
    #include <windows.h>
#else
    #include <termios.h>
    #include <unistd.h>
    #include <sys/select.h>
#endif

/**
 * @brief 键盘输入工具类
 * 
 * 处理平台特定的键盘输入，用于遥操作控制。
 * 提供 Linux/Mac 和 Windows 的非阻塞按键检测。
 */
class KeyboardInput {
public:
    KeyboardInput();
    ~KeyboardInput();
    
    /**
     * @brief 获取按键（非阻塞）
     * @return 按下的键字符，如果没有按键则返回空字符串
     */
    std::string getKey();

private:
#ifndef _WIN32
    struct termios oldt_, newt_;
#endif
};

/**
 * @brief 遥操作控制节点类
 * 
 * Python TeleopControl 类的 C++ 等效实现。
 * 处理键盘输入并发布 Twist 消息用于机器人控制。
 */
class TeleopControl : public rclcpp::Node {
public:
    /**
     * @brief 构造函数
     * @param node_name ROS2 节点名称
     * @param robot_name 机器人名称（用于命名空间/话题）
     */
    TeleopControl(const std::string& node_name, const std::string& robot_name);
    
    /**
     * @brief 运行主控制循环
     */
    void runControlLoop();

private:
    rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_vel_pub_;
    std::string machine_type_;
    double LIN_VEL_;
    double ANG_VEL_;
    double control_linear_vel_;
    double control_angular_vel_;
    double last_x_;
    double last_z_;
    int count_;
};

#endif // MY_TELEOP_KEY_CONTROL__TELEOP_KEY_CONTROL_HPP_
