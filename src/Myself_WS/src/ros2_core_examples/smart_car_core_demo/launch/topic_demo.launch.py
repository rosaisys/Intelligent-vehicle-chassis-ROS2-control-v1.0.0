# 修正后的topic_demo.launch.py
from launch import LaunchDescription
from launch_ros.actions import Node

def generate_launch_description():
    return LaunchDescription([
        Node(
            package='smart_car_core_demo',
            executable='speed_publisher',
            name='speed_publisher',
            output='screen'
        ),
        
        Node(
            package='smart_car_core_demo',
            executable='speed_subscribermy',
            name='speed_subscribermy',
            output='screen'
        ),
        
        Node(  # ✅ 修正：使用Node，不是None
            package='ros_robot_controller',
            executable='ros_robot_controller',
            name='ros_robot_controller',
            output='screen',
            parameters=[{'imu_frame': 'imu_link'}]
        )
    ])
