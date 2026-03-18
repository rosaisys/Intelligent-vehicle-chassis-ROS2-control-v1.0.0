/**
 * @file peripherals.cpp
 * @brief teleop_key_control.launch.py 的 C++ 实现
 * 
 * 本文件提供了与 Python launch 文件 teleop_key_control.launch.py 等效的 C++ 功能。
 * 它设置了 ROS2 节点，包含正确的命名空间和参数配置，用于遥操作控制。
 * 
 * C++ 转换说明：
 * - Python launch 动作被替换为 C++ ROS2 节点初始化
 * - 环境变量处理使用 std::getenv()
 * - ROS2 命名空间通过节点选项设置
 */

#include <iostream>
#include <cstdlib>
#include <string>
#include <memory>
#include <thread>
#include <chrono>
#include <cmath>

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
    KeyboardInput() {
#ifndef _WIN32
        // Save terminal settings for Linux/Mac
        tcgetattr(STDIN_FILENO, &oldt_);
        newt_ = oldt_;
        newt_.c_lflag &= ~(ICANON | ECHO);
#endif
    }
    
    ~KeyboardInput() {
#ifndef _WIN32
        // Restore terminal settings
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt_);
#endif
    }
    
    /**
     * @brief 获取按键（非阻塞）
     * @return 按下的键字符，如果没有按键则返回空字符串
     */
    std::string getKey() {
#ifdef _WIN32
        // Windows implementation
        if (_kbhit()) {
            char ch = _getch();
            return std::string(1, ch);
        }
        return "";
#else
        // Linux/Mac implementation
        tcsetattr(STDIN_FILENO, TCSANOW, &newt_);
        
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(STDIN_FILENO, &readfds);
        
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000; // 0.1 second
        
        int retval = select(STDIN_FILENO + 1, &readfds, NULL, NULL, &timeout);
        
        if (retval == -1) {
            std::cerr << "select() error" << std::endl;
            return "";
        } else if (retval) {
            char ch;
            read(STDIN_FILENO, &ch, 1);
            return std::string(1, ch);
        }
        
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt_);
        return "";
#endif
    }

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
    TeleopControl(const std::string& node_name, const std::string& robot_name) 
        : Node(node_name) {
        
        // Set node namespace from robot_name
        // Note: In C++, namespace is typically set via NodeOptions
        // For simplicity, we'll prepend namespace to topic names
        
        // Get machine type from environment
        const char* machine_type_env = std::getenv("MACHINE_TYPE");
        machine_type_ = machine_type_env ? std::string(machine_type_env) : "";
        
        // Configure velocity parameters based on machine type
        if (machine_type_ != "JetRover_Acker") {
            // Default: Mecanum/Differential drive robot
            LIN_VEL_ = 0.2;      // Linear velocity (m/s)
            ANG_VEL_ = 0.5;      // Angular velocity (rad/s)
        } else {
            // Ackermann steering robot
            LIN_VEL_ = 0.2;
            // Calculate angular velocity for Ackermann steering
            ANG_VEL_ = LIN_VEL_ / (0.213 / std::tan(0.628));
        }
        
        // Initialize control variables
        control_linear_vel_ = 0.0;
        control_angular_vel_ = 0.0;
        last_x_ = 0.0;
        last_z_ = 0.0;
        count_ = 0;
        
        // Create publisher with namespace
        std::string topic_name = robot_name + "/controller/cmd_vel";
        cmd_vel_pub_ = this->create_publisher<geometry_msgs::msg::Twist>(
            topic_name, 1);
        
        RCLCPP_INFO(this->get_logger(), 
                   "TeleopControl node initialized for robot: %s", 
                   robot_name.c_str());
        RCLCPP_INFO(this->get_logger(), 
                   "Machine type: %s", 
                   machine_type_.empty() ? "Default" : machine_type_.c_str());
    }
    
    /**
     * @brief 运行主控制循环
     */
    void runControlLoop() {
        RCLCPP_INFO(this->get_logger(), 
                   "Control Your Robot!\n"
                   "Moving around:\n"
                   "        w\n"
                   "   a    s    d\n"
                   "CTRL-C to quit");
        
        KeyboardInput keyboard;
        
        // Reset control variables
        control_linear_vel_ = 0.0;
        control_angular_vel_ = 0.0;
        last_x_ = 0.0;
        last_z_ = 0.0;
        count_ = 0;
        
        while (rclcpp::ok()) {
            std::string key = keyboard.getKey();
            
            if (machine_type_ != "JetRover_Acker") {
                // Mecanum/Differential drive robot control logic
                if (key == "w") {
                    control_linear_vel_ = LIN_VEL_;
                } else if (key == "a") {
                    control_angular_vel_ = ANG_VEL_;
                    control_linear_vel_ = 0.0;
                } else if (key == "d") {
                    control_angular_vel_ = -ANG_VEL_;
                    control_linear_vel_ = 0.0;
                } else if (key == "s") {
                    control_linear_vel_ = -LIN_VEL_;
                } else if (key.empty()) {
                    // Stop rotation when no key pressed
                    control_angular_vel_ = 0.0;
                } else {
                    if (key == "\x03") {  // CTRL-C
                        break;
                    }
                }
            } else {
                // Ackermann robot control logic
                if (key == "w") {
                    count_ = 0;
                    control_linear_vel_ = LIN_VEL_;
                } else if (key == "a") {
                    count_ = 0;
                    control_angular_vel_ = ANG_VEL_;
                } else if (key == "d") {
                    count_ = 0;
                    control_angular_vel_ = -ANG_VEL_;
                } else if (key == "s") {
                    count_ = 0;
                    control_linear_vel_ = -LIN_VEL_;
                } else if (key.empty()) {
                    // Idle counting, auto-stop after threshold
                    count_++;
                    if (count_ > 5) {
                        count_ = 0;
                        if (control_angular_vel_ != 0) {
                            control_angular_vel_ = 0.0;
                            control_linear_vel_ = 0.0;
                        }
                    }
                } else {
                    count_ = 0;
                    if (key == "\x03") {  // CTRL-C
                        break;
                    }
                }
            }
            
            // Create and publish Twist message
            auto twist = std::make_shared<geometry_msgs::msg::Twist>();
            twist->linear.x = control_linear_vel_;
            twist->linear.y = 0.0;
            twist->linear.z = 0.0;
            twist->angular.x = 0.0;
            twist->angular.y = 0.0;
            twist->angular.z = control_angular_vel_;
            
            // Optimization: Only publish when velocity changes or angular velocity is non-zero
            if (last_x_ != control_linear_vel_ || last_z_ != control_angular_vel_ || control_angular_vel_ != 0) {
                cmd_vel_pub_->publish(*twist);
            }
            
            // Update last velocity values
            last_x_ = control_linear_vel_;
            last_z_ = control_angular_vel_;
            
            // Small delay to prevent CPU overuse
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        // Send stop command before exiting
        auto stop_twist = std::make_shared<geometry_msgs::msg::Twist>();
        stop_twist->linear.x = 0.0;
        stop_twist->linear.y = 0.0;
        stop_twist->linear.z = 0.0;
        stop_twist->angular.x = 0.0;
        stop_twist->angular.y = 0.0;
        stop_twist->angular.z = 0.0;
        cmd_vel_pub_->publish(*stop_twist);
        
        RCLCPP_INFO(this->get_logger(), "TeleopControl node shutting down");
    }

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

/**
 * @brief 主函数 - 等效于 Python launch 文件
 * 
 * 此函数复制了 teleop_key_control.launch.py 的功能：
 * 1. 从 HOST 环境变量获取机器人名称
 * 2. 创建并运行遥操作控制节点
 * 3. 处理正确的关闭
 */
int main(int argc, char** argv) {
    // Initialize ROS2
    rclcpp::init(argc, argv);
    
    // Get robot name from HOST environment variable (equivalent to Python's os.environ['HOST'])
    const char* host_env = std::getenv("HOST");
    std::string robot_name = host_env ? std::string(host_env) : "default_robot";
    
    RCLCPP_INFO(rclcpp::get_logger("main"), 
               "Starting teleop_key_control for robot: %s", 
               robot_name.c_str());
    
    // Create teleoperation control node
    auto node = std::make_shared<TeleopControl>("teleop_key_control", robot_name);
    
    // Run control loop in a separate thread
    std::thread control_thread([node]() {
        node->runControlLoop();
    });
    
    // Spin the node (handles callbacks, if any)
    rclcpp::spin(node);
    
    // Wait for control thread to finish
    control_thread.join();
    
    // Shutdown ROS2
    rclcpp::shutdown();
    
    return 0;
}
