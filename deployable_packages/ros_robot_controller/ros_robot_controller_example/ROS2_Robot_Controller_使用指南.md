# ROS2 机器人控制器使用指南

## 概述

本文档详细介绍了 ROS2 机器人控制器 SDK 和节点的使用方法。该系统由两个核心文件组成：

1. **`ros_robot_controller_sdk.py`** - 底层硬件通信 SDK
2. **`ros_robot_controller_node.py`** - ROS2 节点封装层

这两个文件共同构成了一个完整的机器人控制解决方案，支持多种硬件设备控制，包括电机、舵机、IMU、游戏手柄等。

## 1. 硬件 SDK 详解 (`ros_robot_controller_sdk.py`)

### 1.1 核心类：`Board`

`Board` 类是硬件通信的核心，负责与 STM32 控制器进行串口通信。

#### 初始化参数
```python
def __init__(self, device="/dev/rrc", baudrate=1000000, timeout=5):
```
- `device`: 串口设备路径，默认为 `/dev/rrc`
- `baudrate`: 波特率，默认为 1000000
- `timeout`: 超时时间，默认为 5 秒

#### 通信协议
SDK 使用自定义的二进制通信协议：
```
0xAA 0x55 Length Function ID Data Checksum
```
- **起始字节**: 0xAA 0x55
- **长度**: 数据部分长度
- **功能码**: 指定操作类型
- **ID**: 设备ID
- **数据**: 具体控制数据
- **校验和**: CRC8 校验

### 1.2 主要功能模块

#### 1.2.1 电机控制
```python
def set_motor_speed(self, speeds):
    """
    设置电机速度
    speeds: 二维列表，格式为 [[电机ID, 速度(rps)], ...]
    示例: [[1, 0.5], [2, -0.3], [3, 0.0], [4, 0.8]]
    """
```

#### 1.2.2 LED 控制
```python
def set_led(self, on_time, off_time, repeat=1, led_id=1):
    """
    控制LED闪烁
    on_time: 亮灯时间（秒）
    off_time: 灭灯时间（秒）
    repeat: 重复次数
    led_id: LED ID
    """
```

#### 1.2.3 蜂鸣器控制
```python
def set_buzzer(self, freq, on_time, off_time, repeat=1):
    """
    控制蜂鸣器
    freq: 频率（Hz）
    on_time: 发声时间（秒）
    off_time: 静音时间（秒）
    repeat: 重复次数
    """
```

#### 1.2.4 舵机控制
- **PWM舵机**: `pwm_servo_set_position()`, `pwm_servo_set_offset()`
- **总线舵机**: `bus_servo_set_position()`, `bus_servo_enable_torque()`

#### 1.2.5 传感器数据获取
```python
def get_imu(self):      # 获取IMU数据（加速度计+陀螺仪）
def get_button(self):   # 获取按键状态
def get_gamepad(self):  # 获取游戏手柄数据
def get_sbus(self):     # 获取SBus遥控器数据
def get_battery(self):  # 获取电池电压
```

### 1.3 数据接收机制

SDK 使用多线程接收数据：
```python
threading.Thread(target=self.recv_task, daemon=True).start()
```

数据通过队列存储，确保线程安全：
```python
self.sys_queue = queue.Queue(maxsize=1)
self.imu_queue = queue.Queue(maxsize=1)
# ... 其他队列
```

## 2. ROS2 节点详解 (`ros_robot_controller_node.py`)

### 2.1 节点类：`RosRobotController`

#### 初始化
```python
def __init__(self, name):
    super().__init__(name)
    self.board = Board()
    self.board.enable_reception()
```

#### 2.2 ROS2 话题和服务

##### 发布的话题：
- `~/imu_raw` (`sensor_msgs/Imu`) - IMU 原始数据
- `~/joy` (`sensor_msgs/Joy`) - 游戏手柄数据
- `~/sbus` (`ros_robot_controller_msgs/Sbus`) - SBus 遥控器数据
- `~/button` (`ros_robot_controller_msgs/ButtonState`) - 按键状态
- `~/battery` (`std_msgs/UInt16`) - 电池电压

##### 订阅的话题：
- `~/set_led` (`ros_robot_controller_msgs/LedState`) - LED 控制
- `~/set_buzzer` (`ros_robot_controller_msgs/BuzzerState`) - 蜂鸣器控制
- `~/set_motor` (`ros_robot_controller_msgs/MotorsState`) - 电机控制
- `~/set_oled` (`ros_robot_controller_msgs/OLEDState`) - OLED 显示控制

##### 提供的服务：
- `~/bus_servo/get_state` - 获取总线舵机状态
- `~/pwm_servo/get_state` - 获取PWM舵机状态
- `~/init_finish` - 节点初始化完成确认

### 2.3 数据转换与发布

节点将硬件数据转换为 ROS2 标准消息格式：

#### IMU 数据转换
```python
def pub_imu_data(self, pub):
    data = self.board.get_imu()  # 获取原始数据
    if data is not None:
        ax, ay, az, gx, gy, gz = data
        msg = Imu()
        msg.linear_acceleration.x = ax * self.gravity  # 转换为 m/s²
        msg.angular_velocity.x = math.radians(gx)      # 转换为 rad/s
        # ... 其他转换
        pub.publish(msg)
```

#### 游戏手柄数据转换
```python
def pub_joy_data(self, pub):
    data = self.board.get_gamepad()
    if data is not None:
        msg = Joy()
        msg.axes = data[0]   # 摇杆轴数据
        msg.buttons = data[1] # 按钮数据
        pub.publish(msg)
```

## 3. 使用示例

### 3.1 基本使用流程

#### 步骤1：启动 ROS2 节点
```bash
ros2 run ros_robot_controller ros_robot_controller_node
```

#### 步骤2：控制电机
```python
# Python 示例代码
import rclpy
from rclpy.node import Node
from ros_robot_controller_msgs.msg import MotorsState, MotorState

class MotorControlNode(Node):
    def __init__(self):
        super().__init__('motor_control')
        self.publisher = self.create_publisher(MotorsState, '/ros_robot_controller/set_motor', 10)
        
    def set_motor_speed(self, motor_id, speed):
        msg = MotorsState()
        motor_state = MotorState()
        motor_state.id = motor_id
        motor_state.rps = speed
        msg.data.append(motor_state)
        self.publisher.publish(msg)

# 使用示例
node = MotorControlNode()
node.set_motor_speed(1, 0.5)  # 设置1号电机速度为0.5 rps
node.set_motor_speed(2, -0.3) # 设置2号电机速度为-0.3 rps
```

#### 步骤3：读取传感器数据
```python
# 订阅IMU数据
import rclpy
from rclpy.node import Node
from sensor_msgs.msg import Imu

class IMUSubscriber(Node):
    def __init__(self):
        super().__init__('imu_subscriber')
        self.subscription = self.create_subscription(
            Imu,
            '/ros_robot_controller/imu_raw',
            self.imu_callback,
            10)
    
    def imu_callback(self, msg):
        self.get_logger().info(f'加速度: x={msg.linear_acceleration.x:.2f}, '
                              f'y={msg.linear_acceleration.y:.2f}, '
                              f'z={msg.linear_acceleration.z:.2f}')
        self.get_logger().info(f'角速度: x={msg.angular_velocity.x:.2f}, '
                              f'y={msg.angular_velocity.y:.2f}, '
                              f'z={msg.angular_velocity.z:.2f}')
```

### 3.2 实际应用场景

#### 场景1：麦克纳姆轮底盘控制
```python
# 控制四轮麦克纳姆轮底盘
def set_mecanum_speed(self, vx, vy, omega):
    """
    设置麦克纳姆轮底盘速度
    vx: x方向速度 (m/s)
    vy: y方向速度 (m/s)
    omega: 旋转角速度 (rad/s)
    """
    # 运动学解算（示例）
    wheel_radius = 0.05  # 轮子半径
    wheel_speeds = [
        vx - vy - omega,  # 电机1
        vx + vy - omega,  # 电机2
        vx - vy + omega,  # 电机3
        vx + vy + omega   # 电机4
    ]
    
    # 转换为rps并发送
    msg = MotorsState()
    for i, speed in enumerate(wheel_speeds):
        motor_state = MotorState()
        motor_state.id = i + 1
        motor_state.rps = speed / (2 * math.pi * wheel_radius)
        msg.data.append(motor_state)
    
    self.publisher.publish(msg)
```

#### 场景2：机械臂控制
```python
# 控制机械臂舵机
def control_robot_arm(self, joint_angles):
    """
    控制机械臂关节角度
    joint_angles: 各关节角度列表（度）
    """
    # 将角度转换为舵机位置（假设500-2500对应0-180度）
    positions = []
    for i, angle in enumerate(joint_angles):
        servo_id = i + 1  # 舵机ID
        position = 500 + (angle / 180.0) * 2000  # 线性映射
        positions.append([servo_id, int(position)])
    
    # 发送舵机控制命令
    self.board.bus_servo_set_position(2.0, positions)  # 2秒内移动到目标位置
```

#### 场景3：自动导航与避障
```python
# 结合IMU和激光雷达的导航系统
class NavigationNode(Node):
    def __init__(self):
        super().__init__('navigation_node')
        # 订阅IMU数据
        self.imu_sub = self.create_subscription(
            Imu, '/ros_robot_controller/imu_raw',
            self.imu_callback, 10)
        
        # 订阅激光雷达数据
        self.lidar_sub = self.create_subscription(
            LaserScan, '/scan',
            self.lidar_callback, 10)
        
        # 发布电机控制命令
        self.motor_pub = self.create_publisher(
            MotorsState, '/ros_robot_controller/set_motor', 10)
    
    def imu_callback(self, msg):
        # 使用IMU数据进行航向估计
        self.current_heading = self.calculate_heading(msg)
    
    def lidar_callback(self, msg):
        # 检测障碍物
        obstacles = self.detect_obstacles(msg.ranges)
        
        # 规划避障路径
        target_speed = self.plan_path(obstacles)
        
        # 控制电机
        self.control_motors(target_speed)
```

## 4. 高级功能

### 4.1 舵机状态监控
```python
# 查询舵机状态
def monitor_servos(self):
    # 创建服务客户端
    client = self.create_client(GetBusServoState, '/ros_robot_controller/bus_servo/get_state')
    
    # 准备请求
    request = GetBusServoState.Request()
    cmd = BusServoCmd()
    cmd.id = 1  # 舵机ID
    cmd.get_position = True
    cmd.get_temperature = True
    cmd.get_voltage = True
    request.cmd.append(cmd)
    
    # 发送请求
    future = client.call_async(request)
    
    # 处理响应
    if future.result() is not None:
        response = future.result()
        if response.success:
            for state in response.state:
                self.get_logger().info(f'舵机状态: 位置={state.position}, '
                                      f'温度={state.temperature}°C, '
                                      f'电压={state.voltage}mV')
```

### 4.2 故障检测与恢复
```python
def safety_monitor(self):
    """
    安全监控函数
    """
    while True:
        # 检查电池电压
        battery = self.board.get_battery()
        if battery is not None and battery < 11000:  # 11V阈值
            self.get_logger().warn('电池电压过低！')
            self.emergency_stop()
        
        # 检查电机温度（通过舵机温度传感器）
        servo_temp = self.board.bus_servo_read_temp(1)
        if servo_temp is not None and servo_temp > 70:  # 70°C阈值
            self.get_logger().warn('电机温度过高！')
            self.reduce_power()
        
        time.sleep(1.0)

def emergency_stop(self):
    """紧急停止所有电机"""
    self.board.set_motor_speed([[1, 0], [2, 0], [3, 0], [4, 0]])
    self.board.bus_servo_stop([1, 2, 3, 4, 5, 6])
```

## 5. 调试与故障排除

### 5.1 常见问题

#### 问题1：串口连接失败
**症状**: `Board` 初始化时抛出异常
**解决方案**:
1. 检查串口设备路径：`ls /dev/tty*`
2. 确认用户有串口访问权限：`sudo usermod -a -G dialout $USER`
3. 重启系统使权限生效

#### 问题2：数据接收异常
**症状**: 传感器数据为 `None` 或更新频率过低
**解决方案**:
1. 确认已启用数据接收：`board.enable_reception(True)`
2. 检查串口波特率设置
3. 验证硬件连接是否稳定

#### 问题3：控制响应延迟
**症状**: 控制命令执行有明显延迟
**解决方案**:
1. 减少ROS2话题的QoS深度
2. 优化控制循环频率
3. 检查系统负载

### 5.2 调试工具

#### 实时监控话题
```bash
# 查看所有话题
ros2 topic list

# 查看IMU数据
ros2 topic echo /ros_robot_controller/imu_raw

# 查看游戏手柄数据
ros2 topic echo /ros_robot_controller/joy

# 查看电池电压
ros2 topic echo /ros_robot_controller/battery
```

#### 发送测试命令
```bash
# 控制LED闪烁
ros2 topic pub /ros_robot_controller/set_led ros_robot_controller_msgs/msg/LedState \
  "{id: 1, on_time: 0.1, off_time: 0.5, repeat: 5}"

# 控制蜂鸣器
ros2 topic pub /ros_robot_controller/set_buzzer ros_robot_controller_msgs/msg/BuzzerState \
  "{freq: 2000, on_time: 0.05, off_time: 0.05, repeat: 3}"

# 控制电机
ros2 topic pub /ros_robot_controller/set_motor ros_robot_controller_msgs/msg/MotorsState \
  "{data: [{id: 1, rps: 0.5}, {id: 2, rps: -0.3}]}"
```

## 6. 性能优化建议

### 6.1 通信优化
- 使用合适的QoS设置减少网络负载
- 批量发送控制命令，减少频繁的小数据包
- 合理设置数据发布频率，避免不必要的计算

### 6.2 资源管理
- 及时释放不再使用的资源，避免内存泄漏
- 合理使用线程池，避免创建过多线程
- 定期检查队列状态，防止队列阻塞

### 6.3 代码优化
- 使用异步编程提高并发性能
- 缓存频繁访问的数据，减少重复计算
- 优化数据序列化/反序列化过程

## 7. 扩展与定制

### 7.1 添加新硬件支持
```python
class ExtendedBoard(Board):
    """扩展Board类以支持新硬件"""
    
    def __init__(self, device="/dev/rrc", baudrate=1000000):
        super().__init__(device, baudrate)
        
    def add_custom_function(self, func_code, handler):
        """添加自定义功能处理函数"""
        self.parsers[func_code] = handler
    
    def custom_hardware_control(self, params):
        """自定义硬件控制方法"""
        # 实现自定义控制逻辑
        data = self.pack_custom_data(params)
        self.buf_write(PacketFunction.PACKET_FUNC_NONE, data)
```

### 7.2 创建自定义ROS2节点
```python
class CustomRobotController(RosRobotController):
    """扩展ROS2节点以添加自定义功能"""
    
    def __init__(self, name):
        super().__init__(name)
        
        # 添加自定义话题
        self.custom_pub = self.create_publisher(
            CustomMsg, '~/custom_data', 10)
        
        # 添加自定义服务
        self.custom_service = self.create_service(
            CustomService, '~/custom_service', self.custom_service_callback)
    
    def custom_service_callback(self, request, response):
        """自定义服务回调函数"""
        # 处理服务请求
        result = self.process_custom_request(request)
        response.result = result
        return response
    
    def publish_custom_data(self):
        """发布自定义数据"""
        data = self.collect_custom_data()
        msg = CustomMsg()
        msg.data = data
        msg.header.stamp = self.get_clock().now().to_msg()
        self.custom_pub.publish(msg)
```

### 7.3 集成第三方库
```python
# 集成OpenCV进行视觉处理
import cv2
from cv_bridge import CvBridge

class VisionEnhancedController(RosRobotController):
    """集成计算机视觉功能的控制器"""
    
    def __init__(self, name):
        super().__init__(name)
        self.bridge = CvBridge()
        
        # 订阅摄像头话题
        self.camera_sub = self.create_subscription(
            Image, '/camera/image_raw', self.image_callback, 10)
    
    def image_callback(self, msg):
        """处理摄像头图像"""
        # 转换为OpenCV格式
        cv_image = self.bridge.imgmsg_to_cv2(msg, 'bgr8')
        
        # 进行图像处理
        processed_image = self.process_image(cv_image)
        
        # 根据视觉结果控制机器人
        self.vision_based_control(processed_image)
    
    def process_image(self, image):
        """图像处理函数"""
        # 实现图像处理逻辑
        gray = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
        edges = cv2.Canny(gray, 50, 150)
        return edges
    
    def vision_based_control(self, image):
        """基于视觉的控制"""
        # 分析图像并生成控制命令
        control_command = self.analyze_image(image)
        
        # 发送控制命令
        self.execute_control_command(control_command)
```

## 8. 最佳实践

### 8.1 代码组织
- 将硬件控制逻辑与业务逻辑分离
- 使用配置文件管理参数
- 实现模块化设计，便于维护和扩展

### 8.2 错误处理
```python
def safe_hardware_operation(self, operation, *args, **kwargs):
    """安全的硬件操作包装器"""
    try:
        result = operation(*args, **kwargs)
        return result
    except serial.SerialException as e:
        self.get_logger().error(f'串口通信错误: {e}')
        self.reconnect_serial()
        return None
    except Exception as e:
        self.get_logger().error(f'硬件操作错误: {e}')
        return None
```

### 8.3 日志记录
```python
import logging

class LoggingEnhancedController(RosRobotController):
    """增强日志记录的控制器"""
    
    def __init__(self, name):
        super().__init__(name)
        
        # 配置日志
        self.setup_logging()
    
    def setup_logging(self):
        """配置日志系统"""
        # 创建文件处理器
        file_handler = logging.FileHandler('robot_controller.log')
        file_handler.setLevel(logging.DEBUG)
        
        # 创建控制台处理器
        console_handler = logging.StreamHandler()
        console_handler.setLevel(logging.INFO)
        
        # 设置日志格式
        formatter = logging.Formatter(
            '%(asctime)s - %(name)s - %(levelname)s - %(message)s')
        file_handler.setFormatter(formatter)
        console_handler.setFormatter(formatter)
        
        # 添加处理器
        self.logger.addHandler(file_handler)
        self.logger.addHandler(console_handler)
```

### 8.4 测试策略
```python
import unittest
from unittest.mock import Mock, patch

class TestRobotController(unittest.TestCase):
    """机器人控制器测试类"""
    
    def setUp(self):
        """测试准备"""
        self.controller = RosRobotController('test_controller')
    
    def test_motor_control(self):
        """测试电机控制"""
        # 模拟硬件响应
        with patch.object(self.controller.board, 'set_motor_speed') as mock_method:
            # 发送控制命令
            self.controller.set_motor_state(MotorsState())
            
            # 验证方法被调用
            mock_method.assert_called_once()
    
    def test_sensor_data(self):
        """测试传感器数据获取"""
        # 模拟传感器数据
        test_imu_data = (0.1, 0.2, 0.3, 0.4, 0.5, 0.6)
        with patch.object(self.controller.board, 'get_imu', 
                         return_value=test_imu_data):
            # 获取并验证数据
            data = self.controller.board.get_imu()
            self.assertEqual(data, test_imu_data)
    
    def tearDown(self):
        """测试清理"""
        self.controller.destroy_node()
```

## 9. 总结

### 9.1 核心优势
1. **硬件抽象层**: 提供统一的硬件访问接口，屏蔽底层细节
2. **ROS2集成**: 完整的ROS2生态系统支持
3. **多线程安全**: 线程安全的队列机制确保数据一致性
4. **扩展性强**: 模块化设计便于功能扩展
5. **丰富的硬件支持**: 支持多种传感器和执行器

### 9.2 适用场景
- **教育机器人**: 适用于机器人教学和实验
- **研究平台**: 为算法研究提供硬件基础
- **原型开发**: 快速搭建机器人原型系统
- **竞赛机器人**: 适用于各类机器人竞赛

### 9.3 未来发展方向
1. **更多硬件支持**: 扩展支持更多类型的传感器和执行器
2. **云平台集成**: 与云机器人平台对接
3. **AI功能集成**: 集成机器学习算法
4. **仿真支持**: 提供Gazebo等仿真环境支持
5. **Web界面**: 开发Web控制界面

## 附录

### A. 硬件连接图
```
[STM32控制器]
    |
    |--- 串口通信 --- [ROS2主机]
    |
    |--- 电机接口 --- [电机驱动器] --- [直流电机]
    |
    |--- 舵机接口 --- [舵机]
    |
    |--- 传感器接口 --- [IMU/按键/游戏手柄]
```

### B. 通信协议详细说明
| 字段 | 字节数 | 说明 |
|------|--------|------|
| 起始字节1 | 1 | 0xAA |
| 起始字节2 | 1 | 0x55 |
| 功能码 | 1 | 0-10，对应不同功能 |
| 数据长度 | 1 | 数据部分字节数 |
| ID | 1 | 设备ID（可选） |
| 数据 | N | 具体数据内容 |
| 校验和 | 1 | CRC8校验值 |

### C. 常用命令示例
```python
# 完整的机器人控制示例
def complete_robot_control_example():
    # 1. 初始化
    board = Board()
    board.enable_reception()
    
    # 2. 系统自检
    board.set_led(0.1, 0.1, 3)  # LED闪烁3次
    board.set_buzzer(1000, 0.1, 0.1, 2)  # 蜂鸣器响2次
    
    # 3. 读取传感器数据
    imu_data = board.get_imu()
    battery = board.get_battery()
    
    # 4. 控制执行器
    # 控制电机
    board.set_motor_speed([[1, 0.5], [2, 0.5], [3, -0.5], [4, -0.5]])
    
    # 控制舵机
    board.bus_servo_set_position(1.0, [[1, 500], [2, 750]])
    
    # 5. 监控状态
    servo_temp = board.bus_servo_read_temp(1)
    servo_position = board.bus_servo_read_position(1)
    
    # 6. 安全停止
    board.set_motor_speed([[1, 0], [2, 0], [3, 0], [4, 0]])
    board.bus_servo_stop([1, 2])
```

### D. 故障代码表
| 错误代码 | 含义 | 解决方法 |
|----------|------|----------|
| ERR_001 | 串口打开失败 | 检查设备路径和权限 |
| ERR_002 | 数据校验失败 | 检查硬件连接和波特率 |
| ERR_003 | 硬件响应超时 | 检查硬件电源和连接 |
| ERR_004 | 队列已满 | 增加数据处理频率 |
| ERR_005 | 参数错误 | 检查输入参数范围 |

---

**文档版本**: 1.0  
**最后更新**: 2024年8月20日  
**适用硬件**: JetRover_Mecanum 麦轮小车  
**ROS2版本**: Humble  
**操作系统**: Ubuntu 22.04.4 LTS  

如有问题或建议，请参考项目文档或联系开发者。
