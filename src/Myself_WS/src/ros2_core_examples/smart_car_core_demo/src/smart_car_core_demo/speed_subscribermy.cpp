#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "ros_robot_controller_msgs/msg/motor_state.hpp"
#include "ros_robot_controller_msgs/msg/motors_state.hpp"

using namespace std::chrono_literals;  // C++14 引入的时间字面量操作符
// 例如：
// - `1s` 表示 1 秒
// - `500ms` 表示 500 毫秒
// - `2min` 表示 2 分钟
// - `3h` 表示 3 小时

/**
 * @brief 麦克纳姆轮底盘运动学类 (Mecanum wheel chassis kinematics)
 *
 * 将线速度和角速度转换为四个电机的转速
 */
class MecanumChassis {
  public:
    /**
     * @brief 构造函数
     * @param wheelbase 前后轴距 (m)
     * @param track_width 左右轴距 (m)
     * @param wheel_diameter 轮子直径 (m)
     */
    MecanumChassis(double wheelbase = 0.216, double track_width = 0.195, double wheel_diameter = 0.097)  // 单位m
    {
        wheelbase_      = wheelbase;
        track_width_    = track_width;
        wheel_diameter_ = wheel_diameter;
    }
    /**
     * @brief 速度转换：m/s 转 rps (转/秒)
     * @param speed 线速度 (m/s)
     * @return 转速 (rps)
     */
    double speedTorps(double speed) const { return speed / (M_PI * wheel_diameter_); }

    /**
     * @brief 设置速度
     * @param linear_x X方向线速度 (m/s)
     * @param linear_y Y方向线速度 (m/s)
     * @param angular_z Z方向角速度 (rad/s)
     * @return MotorsState消息，包含四个电机的转速
     */
    ros_robot_controller_msgs::msg::MotorsState setVelocity(double linear_x, double linear_y, double angular_z) const {
        // 麦轮运动学公式
        double factor = (wheelbase_ + track_width_) / 2.0;

        double motor1 = linear_x - linear_y - angular_z * factor;
        double motor2 = linear_x + linear_y - angular_z * factor;
        double motor3 = linear_x + linear_y + angular_z * factor;
        double motor4 = linear_x - linear_y + angular_z * factor;
        // 转换为rps
        std::vector<double> speeds = {speedTorps(motor1),
                                      speedTorps(motor2),
                                      speedTorps(-motor3),  // 注意：电机3和4方向相反
                                      speedTorps(-motor4)};
        // 创建MotorsState消息
        ros_robot_controller_msgs::msg::MotorsState motors_msg;

        for (size_t i = 0; i < speeds.size(); ++i) {
            auto motor_state = ros_robot_controller_msgs::msg::MotorState();
            motor_state.id   = static_cast<uint16_t>(i + 1);  // 电机ID从1开始
            motor_state.rps  = speeds[i];
            motors_msg.data.push_back(motor_state);
        }
        return motors_msg;
    }

  private:
    double wheelbase_;
    double track_width_;
    double wheel_diameter_;
};

class SpeedSubscriber : public rclcpp ::Node {
  private:
    SpeedSubscriber() : Node("speed_subscriber"), chassis_(0.216, 0.195, 0.097) {}

  public:
    MecanumChassis chassis_;
};