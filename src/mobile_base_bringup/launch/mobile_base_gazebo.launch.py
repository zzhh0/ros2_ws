import os

from ament_index_python.packages import get_package_share_directory

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import Command, LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    description_share = get_package_share_directory("mobile_base_description")
    bringup_share = get_package_share_directory("mobile_base_bringup")
    ros_gz_sim_share = get_package_share_directory("ros_gz_sim")

    model_path = os.path.join(
        description_share, "urdf", "mobile_base.urdf.xacro"
    )
    world_path = os.path.join(
        description_share, "worlds", "mobile_base_world.sdf"
    )
    rviz_config_path = os.path.join(
        description_share, "rviz", "mobile_base.rviz"
    )
    bridge_config_path = os.path.join(
        bringup_share, "config", "ros_gz_bridge.yaml"
    )

    use_sim_time = LaunchConfiguration("use_sim_time")
    launch_rviz = LaunchConfiguration("rviz")

    robot_description = Command(["xacro ", model_path])

    return LaunchDescription([
        DeclareLaunchArgument(
            "use_sim_time",
            default_value="true",
            description="Use Gazebo simulation time",
        ),
        DeclareLaunchArgument(
            "rviz",
            default_value="true",
            description="Start RViz2",
        ),
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(
                os.path.join(ros_gz_sim_share, "launch", "gz_sim.launch.py")
            ),
            launch_arguments={
                "gz_args": f"-r {world_path}",
            }.items(),
        ),
        Node(
            package="robot_state_publisher",
            executable="robot_state_publisher",
            name="robot_state_publisher",
            output="screen",
            parameters=[
                {
                    "robot_description": robot_description,
                    "use_sim_time": use_sim_time,
                }
            ],
        ),
        Node(
            package="ros_gz_sim",
            executable="create",
            arguments=[
                "-name", "mobile_base",
                "-topic", "robot_description",
                "-x", "0",
                "-y", "0",
                "-z", "0.1",
            ],
            output="screen",
        ),
        Node(
            package="ros_gz_bridge",
            executable="parameter_bridge",
            name="ros_gz_bridge",
            parameters=[
                {
                    "config_file": bridge_config_path,
                    "use_sim_time": use_sim_time,
                }
            ],
            output="screen",
        ),
        Node(
              package="controller_manager",
              executable="spawner",
              arguments=[
                  "joint_state_broadcaster",
                  "--controller-manager",
                  "/controller_manager",
              ],
              output="screen",
          ),
        Node(
            package="controller_manager",
            executable="spawner",
            arguments=[
                "diff_drive_controller",
                "--controller-manager",
                "/controller_manager",
            ],
            output="screen",
        ),
        Node(
            package="rviz2",
            executable="rviz2",
            name="rviz2",
            output="screen",
            arguments=["-d", rviz_config_path],
            parameters=[{"use_sim_time": use_sim_time}],
            condition=IfCondition(launch_rviz),
        ),
    ])
