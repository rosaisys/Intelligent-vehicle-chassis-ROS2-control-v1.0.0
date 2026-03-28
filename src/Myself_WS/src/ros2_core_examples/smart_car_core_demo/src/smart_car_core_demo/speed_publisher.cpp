#include <chrono>
#include <atomic>
#include <iostream>
#include <iomanip>
#include <memory>
#include <thread>
#include <functional>
#include <cmath>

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
        
        RCLCPP_INFO(this->get_logger(), "开始键盘控制，按CTRL-C退出...");

        while (rclcpp::ok() && !should_stop_) {
            std::string key = keyboard.getKey();
            
            // 处理键盘输入
            processKeyInput(key);
            
            // 发布速度指令（仅在速度变化时发布，减少网络负载）
            publishVelocityIfChanged();
            
            // 控制循环频率：100Hz
            std::this_thread::sleep_for(10ms);
        }

        // 退出前发送停止指令
        publishStopCommand();
        RCLCPP_INFO(this->get_logger(), "控制循环已停止");
    }

    /**
     * @brief 请求停止控制循环
     */
    void stop() {
        should_stop_ = true;
    }

private:
    /**
     * @brief 根据机器类型配置速度参数
     */
    void configureSpeedParameters() {
        if (machine_type_ == "JetRover_Acker") {
            // 阿克曼转向机器人参数
            linear_velocity_ = 0.2;  // 线速度：0.2 m/s
            // 阿克曼转向角速度计算：v = ω * R，R = L / tan(δ)
            // 假设转向角δ=0.628 rad (36度)，轴距L=0.213m
            angular_velocity_ = linear_velocity_ / (0.213 / std::tan(0.628));
            RCLCPP_INFO(this->get_logger(), 
                       "配置为阿克曼转向模式，线速度: %.2f m/s, 角速度: %.2f rad/s",
                       linear_velocity_, angular_velocity_);
        } else {
            // 麦克纳姆轮/差速驱动机器人参数（默认）
            linear_velocity_ = 0.2;   // 线速度：0.2 m/s
            angular_velocity_ = 0.5;  // 角速度：0.5 rad/s
            RCLCPP_INFO(this->get_logger(), 
                       "配置为差速驱动模式，线速度: %.2f m/s, 角速度: %.2f rad/s",
                       linear_velocity_, angular_velocity_);
        }
    }

    /**
     * @brief 处理键盘输入
     * 
     * @param key 按下的键字符
     */
    void processKeyInput(const std::string& key) {
        if (key.empty()) {
            // 无按键时的处理逻辑
            handleNoKeyInput();
            return;
        }

        if (key == "\x03") {  // CTRL-C
            should_stop_ = true;
            return;
        }

        // 重置空闲计数器
        idle_count_ = 0;

        if (machine_type_ == "JetRover_Acker") {
            // 阿克曼机器人控制逻辑
            handleAckermannControl(key);
        } else {
            // 差速驱动机器人控制逻辑
            handleDifferentialControl(key);
        }
    }

    /**
     * @brief 处理差速驱动机器人控制
     */
    void handleDifferentialControl(const std::string& key) {
        if (key == "w") {
            control_linear_vel_ = linear_velocity_;
            control_angular_vel_ = 0.0;
        } else if (key == "s") {
            control_linear_vel_ = -linear_velocity_;
            control_angular_vel_ = 0.0;
        } else if (key == "a") {
            control_angular_vel_ = angular_velocity_;
            control_linear_vel_ = 0.0;
        } else if (key == "d") {
            control_angular_vel_ = -angular_velocity_;
            control_linear_vel_ = 0.0;
        }
    }

    /**
     * @brief 处理阿克曼机器人控制
     */
    void handleAckermannControl(const std::string& key) {
        if (key == "w") {
            control_linear_vel_ = linear_velocity_;
        } else if (key == "s") {
            control_linear_vel_ = -linear_velocity_;
        } else if (key == "a") {
            control_angular_vel_ = angular_velocity_;
        } else if (key == "d") {
            control_angular_vel_ = -angular_velocity_;
        }
    }

    /**
     * @brief 处理无按键输入情况
     */
    void handleNoKeyInput() {
        if (machine_type_ == "JetRover_Acker") {
            // 阿克曼机器人：空闲计数，达到阈值后停止
            idle_count_++;
            if (idle_count_ > 5) {
                control_linear_vel_ = 0.0;
                control_angular_vel_ = 0.0;
                idle_count_ = 0;
            }
        } else {
            // 差速驱动机器人：立即停止旋转，保持线速度
            control_angular_vel_ = 0.0;
        }
    }

    /**
     * @brief 发布速度指令（仅在速度变化时发布）
     */
    void publishVelocityIfChanged() {
        // 检查速度是否有变化
        bool linear_changed = std::abs(control_linear_vel_ - last_published_linear_) > 0.001;
        bool angular_changed = std::abs(control_angular_vel_ - last_published_angular_) > 0.001;
        
        if (linear_changed || angular_changed || control_angular_vel_ != 0.0) {
            auto twist = std::make_unique<geometry_msgs::msg::Twist>();
            twist->linear.x = control_linear_vel_;
            twist->linear.y = 0.0;
            twist->linear.z = 0.0;
            twist->angular.x = 0.0;
            twist->angular.y = 0.0;
            twist->angular.z = control_angular_vel_;
            
            publisher_->publish(*twist);
            
            // 更新最后发布的速度值
            last_published_linear_ = control_linear_vel_;
            last_published_angular_ = control_angular_vel_;
            
            // 显示当前速度
            std::cout << "\r[控制指令] 线速度: " << std::fixed << std::setprecision(2) 
                      << twist->linear.x << " m/s | 角速度: " 
                      << twist->angular.z << " rad/s        " << std::flush;
        }
    }

    /**
     * @brief 发布停止指令
     */
    void publishStopCommand() {
        auto stop_twist = std::make_unique<geometry_msgs::msg::Twist>();
        stop_twist->linear.x = 0.0;
        stop_twist->linear.y = 0.0;
        stop_twist->linear.z = 0.0;
        stop_twist->angular.x = 0.0;
        stop_twist->angular.y = 0.0;
        stop_twist->angular.z = 0.0;
        
        publisher_->publish(*stop_twist);
        RCLCPP_INFO(this->get_logger(), "已发送停止指令");
    }

    /**
     * @brief 显示控制说明
     */
    void printControlInstructions() {
        std::cout << "\n=============================================\n";
        std::cout << "        智能车键盘控制说明\n";
        std::cout << "=============================================\n";
        std::cout << "移动方向：\n";
        std::cout << "            w (前进)\n";
        std::cout << "    a (左转)   s (后退)   d (右转)\n";
        std::cout << "\n特殊按键：\n";
        std::cout << "    CTRL-C : 退出控制程序\n";
        std::cout << "=============================================\n\n";
    }

    // ROS2发布者：用于发布速度指令
    rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr publisher_;
    
    // 机器类型和速度参数
    std::string machine_type_;
    double linear_velocity_;
    double angular_velocity_;
    
    // 控制变量
    double control_linear_vel_;
    double control_angular_vel_;
    double last_published_linear_;
    double last_published_angular_;
    int idle_count_;
    
    // 控制标志
    std::atomic<bool> should_stop_;
};

/**
 * @brief 主函数：ROS2节点入口点
 * 
 * 功能：
 *   1. 初始化ROS2上下文
 *   2. 创建速度控制节点
 *   3. 在单独线程中运行控制循环
 *   4. 处理ROS2回调
 *   5. 清理资源
 */
int main(int argc, char* argv[]) {
    // 初始化ROS2
    rclcpp::init(argc, argv);
    
    // 获取机器人名称（从环境变量或使用默认值）
    const char* host_env = std::getenv("HOST");
    std::string robot_name = host_env ? std::string(host_env) : "smart_car";
    
    RCLCPP_INFO(rclcpp::get_logger("main"), 
                "启动智能车速度控制节点，机器人: %s", 
                robot_name.c_str());
    
    try {
        // 创建速度控制节点（使用智能指针管理）
        auto speed_node = std::make_shared<SpeedPublisher>(robot_name);
        
        // 在单独线程中运行控制循环
        std::thread control_thread([speed_node]() {
            speed_node->runControlLoop();
        });
        
        // 主线程：处理ROS2回调（如果有的话）
        rclcpp::spin(speed_node);
        
        // 请求停止控制循环
        speed_node->stop();
        
        // 等待控制线程结束
        if (control_thread.joinable()) {
            control_thread.join();
        }
        
        RCLCPP_INFO(rclcpp::get_logger("main"), "控制节点正常关闭");
        
    } catch (const std::exception& e) {
        RCLCPP_ERROR(rclcpp::get_logger("main"), 
                    "控制节点异常: %s", e.what());
        return 1;
    }
    
    // 清理ROS2资源
    rclcpp::shutdown();
    return 0;
}
