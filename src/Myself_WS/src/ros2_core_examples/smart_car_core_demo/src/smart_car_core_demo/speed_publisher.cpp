#include <chrono>
#include <atomic>
#include <iostream>
#include <memory>
#include <thread>
#include <functional>

#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"

// 平台特定的键盘输入头文件
#ifdef _WIN32
#include <conio.h>    // Windows: _kbhit(), _getch()
#include <windows.h>
#else
#include <sys/select.h>  // Linux/Mac: 非阻塞键盘检测
#include <termios.h>     // Linux/Mac: 终端模式控制
#include <unistd.h>      // Unix系统调用
#endif

using namespace std::chrono_literals;

/**
 * @brief 跨平台键盘输入工具类
 * 
 * 功能：提供Windows/Linux/Mac系统的非阻塞键盘输入检测
 * 设计原则：RAII资源管理，自动恢复终端设置
 * ROS2通信：无直接ROS2依赖，纯输入工具类
 */
class KeyboardInput {
public:
    /**
     * @brief 构造函数：初始化终端设置
     * 
     * Linux/Mac系统：保存原始终端设置，配置为无缓冲、无回显模式
     * Windows系统：无需特殊初始化
     */
    KeyboardInput() {
#ifndef _WIN32
        // 保存原始终端设置
        tcgetattr(STDIN_FILENO, &original_termios_);
        
        // 配置新终端设置：关闭行缓冲和回显
        struct termios new_termios = original_termios_;
        new_termios.c_lflag &= ~(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &new_termios);
#endif
    }

    /**
     * @brief 析构函数：恢复原始终端设置
     * 
     * Linux/Mac系统：自动恢复终端原始设置
     * Windows系统：无需特殊清理
     */
    ~KeyboardInput() {
#ifndef _WIN32
        tcsetattr(STDIN_FILENO, TCSANOW, &original_termios_);
#endif
    }

    // 禁止拷贝构造和赋值
    KeyboardInput(const KeyboardInput&) = delete;
    KeyboardInput& operator=(const KeyboardInput&) = delete;

    /**
     * @brief 获取按键输入（非阻塞）
     * 
     * @return std::string 按下的键字符，无按键时返回空字符串
     * 
     * Windows实现：使用_kbhit()和_getch()
     * Linux/Mac实现：使用select()进行非阻塞检测
     */
    std::string getKey() const {
#ifdef _WIN32
        // Windows系统：检测键盘输入
        if (_kbhit()) {
            char ch = _getch();
            return std::string(1, ch);
        }
        return "";
#else
        // Linux/Mac系统：使用select进行非阻塞检测
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(STDIN_FILENO, &readfds);

        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000;  // 100ms超时，防止CPU占用过高

        int retval = select(STDIN_FILENO + 1, &readfds, nullptr, nullptr, &timeout);
        
        if (retval == -1) {
            std::cerr << "select() error" << std::endl;
            return "";
        } else if (retval > 0) {
            char ch;
            if (read(STDIN_FILENO, &ch, 1) == 1) {
                return std::string(1, ch);
            }
        }
        
        return "";
#endif
    }

private:
#ifndef _WIN32
    struct termios original_termios_;  // Linux/Mac: 原始终端设置
#endif
};

/**
 * @brief 智能车速度控制节点
 * 
 * 功能：通过键盘控制智能车运动，发布速度指令到/cmd_vel话题
 * ROS2通信机制：
 *   - 发布者：geometry_msgs::msg::Twist 类型，话题名 "cmd_vel"
 *   - QoS设置：默认10个消息的队列深度
 *   - 节点类型：rclcpp::Node
 * 
 * 支持两种机器人类型：
 *   1. 麦克纳姆轮/差速驱动机器人：直接速度控制
 *   2. 阿克曼转向机器人：转向角度计算
 */
class SpeedPublisher : public rclcpp::Node {
public:
    /**
     * @brief 构造函数：初始化ROS2节点和参数
     * 
     * @param robot_name 机器人名称，用于日志标识
     */
    explicit SpeedPublisher(const std::string& robot_name = "smart_car")
        : Node("speed_publisher"),
          control_linear_vel_(0.0),
          control_angular_vel_(0.0),
          last_published_linear_(0.0),
          last_published_angular_(0.0),
          idle_count_(0),
          should_stop_(false) {
        
        // 初始化ROS2发布者：发布到/cmd_vel话题
        publisher_ = this->create_publisher<geometry_msgs::msg::Twist>(
            "cmd_vel", 
            10  // QoS队列深度
        );

        // 获取机器类型环境变量
        const char* machine_type_env = std::getenv("MACHINE_TYPE");
        machine_type_ = machine_type_env ? std::string(machine_type_env) : "";

        // 根据机器类型配置速度参数
        configureSpeedParameters();

        RCLCPP_INFO(this->get_logger(), 
                   "速度控制节点已启动，机器人类型: %s, 名称: %s",
                   machine_type_.c_str(), robot_name.c_str());
        
        // 显示控制说明
        printControlInstructions();
    }

    /**
     * @brief 运行主控制循环
     * 
     * 功能：持续检测键盘输入，根据按键更新速度指令并发布
     * 控制逻辑：
     *   - W/S键：控制前进/后退线速度
     *   - A/D键：控制左转/右转角速度
     *   - CTRL-C：退出控制循环
     *   - 无按键：根据机器类型执行不同的停止逻辑
     */
    void runControlLoop() {
        KeyboardInput keyboard;
        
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
                publisher_->publish(*twist);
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
        auto message       = std::make_shared<geometry_msgs::msg::Twist>();
        message->linear.x  = 0.0;
        message->linear.y  = 0.0;
        message->linear.z  = 0.0;
        message->angular.x = 0.0;
        message->angular.y = 0.0;
        message->angular.z = 0.0;
        publisher_->publish(*message);

        RCLCPP_INFO(this->get_logger(), "遥操作控制节点正在关闭");
        
        // auto message         = geometry_msgs::msg::Twist();
        // message.linear.x  = 0.3;  // 设置线速度为0.1 m/s
        // message.linear.y  = 0.0;
        // message.linear.z  = 0.0;
        // message.angular.x = 0.0;
        // message.angular.y = 0.0;
        // message.angular.z = 0.0;  // 设置角速度为0.0 rad/s
        // publisher_->publish(message);

        // 打印日志
        RCLCPP_INFO(this->get_logger(),
                    "发布车速度指令：线速度=%.2f m/s, 角速度=%.2f rad/s",
                    message.linear.x,
                    message.angular.z);
    }
    rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr publisher_;
    rclcpp::TimerBase::SharedPtr                            timer_;
    std::string                                             machine_type_;
    double                                                  LIN_VEL_;
    double                                                  ANG_VEL_;
    double                                                  control_linear_vel_;
    double                                                  control_angular_vel_;
    double                                                  last_x_;
    double                                                  last_z_;
    int                                                     count_;
};

int main(int argc, char *argv[]) {
    rclcpp::init(argc, argv);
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

    rclcpp::spin(std::make_shared<SpeedPublisher>());
    rclcpp::shutdown();
    return 0;
}
