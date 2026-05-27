from launch import LaunchDescription
from launch_ros.actions import Node

def generate_launch_description():
    return LaunchDescription(
        [
            Node(
                package='mobile_base_controller',
                executable='mobile_base_controller_node',
                name='mobile_base_controller_node',
                output='screen'
                )
        ]
    )