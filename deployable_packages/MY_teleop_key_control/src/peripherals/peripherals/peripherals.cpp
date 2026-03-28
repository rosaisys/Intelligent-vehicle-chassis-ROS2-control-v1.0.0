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

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

// ROS2 includes
#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"

// Platform-specific includes for keyboard input
#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#else
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

/**
 * @brief 键盘输入工具类
 *
 * 处理平台特定的键盘输入，用于遥操作控制。
 * 提供 Linux/Mac 和 Windows 的非阻塞按键检测。
 */
// 跨平台键盘输入类：Windows / Linux 通用，无需回车实时获取按键
class KeyboardInput {
  public:
    // 构造函数：程序启动时初始化终端模式
    KeyboardInput() {
#ifndef _WIN32
        // Linux / Mac 系统：保存当前终端原始设置，用于后续恢复
        tcgetattr(STDIN_FILENO, &oldt_);
        newt_ = oldt_;                      // 复制一份终端配置
        newt_.c_lflag &= ~(ICANON | ECHO);  // 关闭标准行缓冲 + 关闭输入回显

        cleanup_ = std::unique_ptr<void,std::function<void(void*)>>{
            nullptr,[this](void*){
                tcsetattr(STDIN_FILENO, TCSANOW, &oldt_);
            }
        };
#endif
    }



    /**
     * @brief 获取按键（非阻塞）
     * @return 按下的键字符，如果没有按键则返回空字符串
     */
    std::string getKey() {
#ifdef _WIN32
        // Windows系统实现：检测是否有按键按下
        if (_kbhit()) {
            char ch = _getch();  // 读取按键字符（不回显）
            return std::string(1, ch);
        }
        return "";  // 无按键返回空字符串
#else
        // Linux/Mac系统实现：设置为无缓冲、无回显模式
        tcsetattr(STDIN_FILENO, TCSANOW, &newt_);

        fd_set readfds;                  // 文件描述符集合，用于监听键盘输入
        FD_ZERO(&readfds);               // 清空集合
        FD_SET(STDIN_FILENO, &readfds);  // 将标准输入（键盘）加入监听

        struct timeval timeout;    // 设置select超时时间
        timeout.tv_sec  = 0;       // 秒数 = 0
        timeout.tv_usec = 100000;  // 微秒数 = 0.1秒（防止CPU占用过高）

        // 非阻塞检测键盘是否有输入
        int retval = select(STDIN_FILENO + 1, &readfds, NULL, NULL, &timeout);

        if (retval == -1) {  // select函数出错
            std::cerr << "select() 错误" << std::endl;
            return "";
        } else if (retval) {  // 有按键按下
            char ch;
            read(STDIN_FILENO, &ch, 1);  // 读取一个字符
            return std::string(1, ch);
        }

        // 无按键：恢复终端原始模式，返回空
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt_);
        return "";
#endif
    }

  private:
#ifndef _WIN32
    // Linux/Mac 专用：保存终端原始设置 & 新设置
    struct termios oldt_, newt_;

    // ✅ 智能指针：负责自动恢复终端设置
    std::unique_ptr<void, std::function<void(void *)>> cleanup_;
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
    TeleopControl(const std::string &node_name, const std::string &robot_name) : Node(node_name) {
        // 根据机器人名称设置节点命名空间
        // 注意：在C++中，命名空间通常通过NodeOptions设置
        // 为简化实现，我们将命名空间前缀添加到话题名称中

        // 从环境变量获取机器类型
        const char *machine_type_env = std::getenv("MACHINE_TYPE");
        machine_type_                = machine_type_env ? std::string(machine_type_env) : "";

        // 根据机器类型配置速度参数
        if (machine_type_ != "JetRover_Acker") {
            // 默认：麦克纳姆轮/差速驱动机器人
            LIN_VEL_ = 0.2;  // 线速度 (米/秒)
            ANG_VEL_ = 0.5;  // 角速度 (弧度/秒)
        } else {
            // 阿克曼转向机器人
            LIN_VEL_ = 0.2;
            // 计算阿克曼转向的角速度
            ANG_VEL_ = LIN_VEL_ / (0.213 / std::tan(0.628));
        }

        // 初始化控制变量
        control_linear_vel_  = 0.0;
        control_angular_vel_ = 0.0;
        last_x_              = 0.0;
        last_z_              = 0.0;
        count_               = 0;

        // 创建带命名空间的发布者
        std::string topic_name = robot_name + "/controller/cmd_vel";
        cmd_vel_pub_           = this->create_publisher<geometry_msgs::msg::Twist>(topic_name, 1);

        RCLCPP_INFO(this->get_logger(), "遥操作控制节点已初始化，机器人: %s", robot_name.c_str());
        RCLCPP_INFO(this->get_logger(), "机器类型: %s", machine_type_.empty() ? "默认" : machine_type_.c_str());
    }

    /**
     * @brief 运行主控制循环
     */
    void runControlLoop() {
        RCLCPP_INFO(this->get_logger(),
                    "控制您的机器人！\n"
                    "移动方向：\n"
                    "        w\n"
                    "   a    s    d\n"
                    "按CTRL-C退出");

        KeyboardInput keyboard;

        // 重置控制变量
        control_linear_vel_  = 0.0;
        control_angular_vel_ = 0.0;
        last_x_              = 0.0;
        last_z_              = 0.0;
        count_               = 0;

        while (rclcpp::ok()) {
            std::string key = keyboard.getKey();

            if (machine_type_ != "JetRover_Acker") {
                // 麦克纳姆轮/差速驱动机器人控制逻辑
                if (key == "w") {
                    control_linear_vel_ = LIN_VEL_;
                } else if (key == "a") {
                    control_angular_vel_ = ANG_VEL_;
                    control_linear_vel_  = 0.0;
                } else if (key == "d") {
                    control_angular_vel_ = -ANG_VEL_;
                    control_linear_vel_  = 0.0;
                } else if (key == "s") {
                    control_linear_vel_ = -LIN_VEL_;
                } else if (key.empty()) {
                    // 无按键时停止旋转
                    control_angular_vel_ = 0.0;
                } else {
                    if (key == "\x03") {  // CTRL-C
                        break;
                    }
                }
            } else {
                // 阿克曼机器人控制逻辑
                if (key == "w") {
                    count_              = 0;
                    control_linear_vel_ = LIN_VEL_;
                } else if (key == "a") {
                    count_               = 0;
                    control_angular_vel_ = ANG_VEL_;
                } else if (key == "d") {
                    count_               = 0;
                    control_angular_vel_ = -ANG_VEL_;
                } else if (key == "s") {
                    count_              = 0;
                    control_linear_vel_ = -LIN_VEL_;
                } else if (key.empty()) {
                    // 空闲计数，达到阈值后自动停止
                    count_++;
                    if (count_ > 5) {
                        count_ = 0;
                        if (control_angular_vel_ != 0) {
                            control_angular_vel_ = 0.0;
                            control_linear_vel_  = 0.0;
                        }
                    }
                } else {
                    count_ = 0;
                    if (key == "\x03") {  // CTRL-C
                        break;
                    }
                }
            }

            // 创建并发布Twist消息
            auto twist       = std::make_shared<geometry_msgs::msg::Twist>();
            twist->linear.x  = control_linear_vel_;
            twist->linear.y  = 0.0;
            twist->linear.z  = 0.0;
            twist->angular.x = 0.0;
            twist->angular.y = 0.0;
            twist->angular.z = control_angular_vel_;

            // 优化：仅在速度变化或角速度非零时发布
            if (last_x_ != control_linear_vel_ || last_z_ != control_angular_vel_ || control_angular_vel_ != 0) {
                cmd_vel_pub_->publish(*twist);
            }

            // 更新上一次速度值
            last_x_ = control_linear_vel_;
            last_z_ = control_angular_vel_;

            // 小延迟防止CPU过度使用
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            std::cout << "\r[发送指令] 线速度: " << twist->linear.x << " m/s | 角速度: " << twist->angular.z << " rad/s"
                      << std::flush;
        }

        // 退出前发送停止指令
        auto stop_twist       = std::make_shared<geometry_msgs::msg::Twist>();
        stop_twist->linear.x  = 0.0;
        stop_twist->linear.y  = 0.0;
        stop_twist->linear.z  = 0.0;
        stop_twist->angular.x = 0.0;
        stop_twist->angular.y = 0.0;
        stop_twist->angular.z = 0.0;
        cmd_vel_pub_->publish(*stop_twist);

        RCLCPP_INFO(this->get_logger(), "遥操作控制节点正在关闭");
    }

  private:
    rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_vel_pub_;
    std::string                                             machine_type_;
    double                                                  LIN_VEL_;
    double                                                  ANG_VEL_;
    double                                                  control_linear_vel_;
    double                                                  control_angular_vel_;
    double                                                  last_x_;
    double                                                  last_z_;
    int                                                     count_;
};

/**
 * @brief 主函数 - 等效于 Python launch 文件
 *
 * 此函数复制了 teleop_key_control.launch.py 的功能：
 * 1. 从 HOST 环境变量获取机器人名称
 * 2. 创建并运行遥操作控制节点
 * 3. 处理正确的关闭
 */
int main(int argc, char **argv) {
    // 初始化ROS2
    rclcpp::init(argc, argv);

    // 从HOST环境变量获取机器人名称（等效于Python的os.environ['HOST']）
    const char *host_env   = std::getenv("HOST");
    std::string robot_name = host_env ? std::string(host_env) : "default_robot";

    RCLCPP_INFO(rclcpp::get_logger("main"), "启动遥操作控制，机器人: %s", robot_name.c_str());

    // 创建遥操作控制节点
    auto node = std::make_shared<TeleopControl>("teleop_key_control", robot_name);

    // 在单独线程中运行控制循环
    std::thread control_thread([node]() { node->runControlLoop(); });

    // 旋转节点（处理回调，如果有的话）
    rclcpp::spin(node);

    // 等待控制线程完成
    control_thread.join();

    // 关闭ROS2
    rclcpp::shutdown();

    return 0;
}
