# 第 6 周：接入 Gazebo Harmonic / Gazebo Sim 落地方案

本文档说明如何把当前移动底盘项目从手写模拟节点，推进到 Gazebo Sim 仿真链路。

目标是让 Gazebo 负责物理运动、差速驱动和 LiDAR 传感器数据，ROS 2 侧通过 `ros_gz_bridge` 接收 `/odom`、`/tf`、`/scan`，并在 RViz2 中同步显示。

## 目标链路

第 4、5 周当前链路：

```text
mobile_base_controller_node
  -> 根据 /cmd_vel 积分
  -> 发布 /odom
  -> 发布 /tf
  -> 发布 /scan
```

第 6 周 Gazebo 链路：

```text
/cmd_vel
  -> ros_gz_bridge
  -> Gazebo DiffDrive 插件
  -> Gazebo 物理仿真
  -> Gazebo 发布 odom / tf / scan
  -> ros_gz_bridge
  -> ROS 2 /odom /tf /scan
  -> RViz2 显示 RobotModel / Odometry / LaserScan / TF
```

关键原则：

```text
第 6 周不要再启动 mobile_base_controller_node。
```

否则会出现 Gazebo 和手写节点同时发布 `/odom`、`/tf`、`/scan`，导致数据源冲突。

## 新增和修改文件

建议新增：

```text
src/mobile_base_description/worlds/mobile_base_world.sdf
src/mobile_base_bringup/config/ros_gz_bridge.yaml
src/mobile_base_bringup/launch/mobile_base_gazebo.launch.py
```

建议修改：

```text
src/mobile_base_description/urdf/mobile_base.urdf.xacro
src/mobile_base_description/CMakeLists.txt
src/mobile_base_bringup/CMakeLists.txt
src/mobile_base_bringup/package.xml
```

## 依赖准备

需要 Gazebo Sim / Harmonic 相关 ROS 2 包：

```bash
sudo apt update
sudo apt install \
  ros-$ROS_DISTRO-ros-gz-sim \
  ros-$ROS_DISTRO-ros-gz-bridge
```

如果当前 ROS 发行版和 Gazebo Harmonic 使用组合包，例如 `ros-humble-ros-gzharmonic`，以本机 apt 源实际包名为准。

检查命令：

```bash
ros2 pkg prefix ros_gz_sim
ros2 pkg prefix ros_gz_bridge
gz sim --versions
```

## URDF / Xacro 修改

当前 `mobile_base.urdf.xacro` 已经有：

```text
base_link
left_wheel
right_wheel
laser
base_link -> laser fixed joint
```

Gazebo 需要额外具备：

```text
collision
inertial
Gazebo DiffDrive 插件
Gazebo LiDAR sensor
```

### base_link 增加 collision 和 inertial

在 `base_link` 的 `<visual>` 后增加：

```xml
<collision>
  <origin xyz="0 0 0.075" rpy="0 0 0"/>
  <geometry>
    <box size="${base_length} ${base_width} ${base_height}"/>
  </geometry>
</collision>

<inertial>
  <origin xyz="0 0 0.075" rpy="0 0 0"/>
  <mass value="5.0"/>
  <inertia ixx="0.06" ixy="0.0" ixz="0.0"
           iyy="0.12" iyz="0.0"
           izz="0.15"/>
</inertial>
```

### 左右轮增加 collision 和 inertial

在 `left_wheel` 和 `right_wheel` 的 `<visual>` 后分别增加：

```xml
<collision>
  <origin xyz="0 0 0" rpy="1.5708 0 0"/>
  <geometry>
    <cylinder radius="${wheel_radius}" length="${wheel_width}"/>
  </geometry>
</collision>

<inertial>
  <origin xyz="0 0 0" rpy="0 0 0"/>
  <mass value="0.5"/>
  <inertia ixx="0.001" ixy="0.0" ixz="0.0"
           iyy="0.001" iyz="0.0"
           izz="0.001"/>
</inertial>
```

### 增加差速驱动插件

在 `</robot>` 前增加：

```xml
<gazebo>
  <plugin
    filename="gz-sim-diff-drive-system"
    name="gz::sim::systems::DiffDrive">
    <left_joint>left_wheel_joint</left_joint>
    <right_joint>right_wheel_joint</right_joint>
    <wheel_separation>0.40</wheel_separation>
    <wheel_radius>0.08</wheel_radius>
    <odom_publish_frequency>50</odom_publish_frequency>
    <topic>/cmd_vel</topic>
    <odom_topic>/odom</odom_topic>
    <tf_topic>/tf</tf_topic>
    <frame_id>odom</frame_id>
    <child_frame_id>base_link</child_frame_id>
  </plugin>
</gazebo>
```

### 增加仿真 LiDAR

在 `</robot>` 前增加：

```xml
<gazebo reference="laser">
  <sensor name="lidar" type="gpu_lidar">
    <pose>0 0 0 0 0 0</pose>
    <topic>/scan</topic>
    <update_rate>10</update_rate>
    <ray>
      <scan>
        <horizontal>
          <samples>360</samples>
          <resolution>1</resolution>
          <min_angle>-3.14159</min_angle>
          <max_angle>3.14159</max_angle>
        </horizontal>
      </scan>
      <range>
        <min>0.12</min>
        <max>5.0</max>
        <resolution>0.01</resolution>
      </range>
      <noise>
        <type>gaussian</type>
        <mean>0.0</mean>
        <stddev>0.01</stddev>
      </noise>
    </ray>
    <always_on>true</always_on>
    <visualize>true</visualize>
  </sensor>
</gazebo>
```

## Gazebo world

新建：

```text
src/mobile_base_description/worlds/mobile_base_world.sdf
```

内容：

```xml
<?xml version="1.0" ?>
<sdf version="1.9">
  <world name="mobile_base_world">
    <plugin
      filename="gz-sim-physics-system"
      name="gz::sim::systems::Physics"/>
    <plugin
      filename="gz-sim-user-commands-system"
      name="gz::sim::systems::UserCommands"/>
    <plugin
      filename="gz-sim-scene-broadcaster-system"
      name="gz::sim::systems::SceneBroadcaster"/>
    <plugin
      filename="gz-sim-sensors-system"
      name="gz::sim::systems::Sensors">
      <render_engine>ogre2</render_engine>
    </plugin>

    <light name="sun" type="directional">
      <pose>0 0 10 0 0 0</pose>
      <diffuse>0.8 0.8 0.8 1</diffuse>
      <specular>0.2 0.2 0.2 1</specular>
      <direction>-0.5 0.1 -0.9</direction>
    </light>

    <model name="ground_plane">
      <static>true</static>
      <link name="link">
        <collision name="collision">
          <geometry>
            <plane>
              <normal>0 0 1</normal>
              <size>20 20</size>
            </plane>
          </geometry>
        </collision>
        <visual name="visual">
          <geometry>
            <plane>
              <normal>0 0 1</normal>
              <size>20 20</size>
            </plane>
          </geometry>
          <material>
            <ambient>0.6 0.6 0.6 1</ambient>
            <diffuse>0.6 0.6 0.6 1</diffuse>
          </material>
        </visual>
      </link>
    </model>

    <model name="box_obstacle">
      <static>true</static>
      <pose>1.5 0 0.25 0 0 0</pose>
      <link name="link">
        <collision name="collision">
          <geometry>
            <box>
              <size>0.4 0.4 0.5</size>
            </box>
          </geometry>
        </collision>
        <visual name="visual">
          <geometry>
            <box>
              <size>0.4 0.4 0.5</size>
            </box>
          </geometry>
        </visual>
      </link>
    </model>
  </world>
</sdf>
```

## ros_gz_bridge 配置

新建：

```text
src/mobile_base_bringup/config/ros_gz_bridge.yaml
```

内容：

```yaml
- ros_topic_name: "/cmd_vel"
  gz_topic_name: "/cmd_vel"
  ros_type_name: "geometry_msgs/msg/Twist"
  gz_type_name: "gz.msgs.Twist"
  direction: ROS_TO_GZ

- ros_topic_name: "/odom"
  gz_topic_name: "/odom"
  ros_type_name: "nav_msgs/msg/Odometry"
  gz_type_name: "gz.msgs.Odometry"
  direction: GZ_TO_ROS

- ros_topic_name: "/scan"
  gz_topic_name: "/scan"
  ros_type_name: "sensor_msgs/msg/LaserScan"
  gz_type_name: "gz.msgs.LaserScan"
  direction: GZ_TO_ROS

- ros_topic_name: "/tf"
  gz_topic_name: "/tf"
  ros_type_name: "tf2_msgs/msg/TFMessage"
  gz_type_name: "gz.msgs.Pose_V"
  direction: GZ_TO_ROS
```

说明：

```text
/cmd_vel: ROS 2 -> Gazebo
/odom: Gazebo -> ROS 2
/scan: Gazebo -> ROS 2
/tf: Gazebo -> ROS 2
```

## Gazebo + RViz2 组合启动

新建：

```text
src/mobile_base_bringup/launch/mobile_base_gazebo.launch.py
```

内容：

```python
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
            package="rviz2",
            executable="rviz2",
            name="rviz2",
            output="screen",
            arguments=["-d", rviz_config_path],
            parameters=[{"use_sim_time": use_sim_time}],
            condition=IfCondition(launch_rviz),
        ),
    ])
```

## CMake 安装配置

### mobile_base_description

修改：

```text
src/mobile_base_description/CMakeLists.txt
```

确保安装 `worlds`：

```cmake
install(
  DIRECTORY urdf rviz worlds
  DESTINATION share/${PROJECT_NAME}
)
```

### mobile_base_bringup

修改：

```text
src/mobile_base_bringup/CMakeLists.txt
```

确保安装 `launch` 和 `config`：

```cmake
install(
  DIRECTORY launch config
  DESTINATION share/${PROJECT_NAME}
)
```

## package.xml 依赖

修改：

```text
src/mobile_base_bringup/package.xml
```

增加：

```xml
<exec_depend>ros_gz_sim</exec_depend>
<exec_depend>ros_gz_bridge</exec_depend>
<exec_depend>robot_state_publisher</exec_depend>
<exec_depend>rviz2</exec_depend>
<exec_depend>xacro</exec_depend>
```

如果 bridge 配置里桥接 `/tf`，还建议保证存在：

```xml
<exec_depend>tf2_ros</exec_depend>
<exec_depend>tf2_msgs</exec_depend>
```

## 构建

```bash
cd /home/zh/work_zh/ros2_ws
colcon build
source install/setup.bash
```

## 启动

```bash
ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py
```

注意：不要同时启动旧的：

```bash
ros2 launch mobile_base_bringup mobile_base.launch.py
```

旧 launch 会启动 `mobile_base_controller_node`，它会和 Gazebo 数据源冲突。

## 发送速度指令

另开终端：

```bash
cd /home/zh/work_zh/ros2_ws
source install/setup.bash

ros2 topic pub /cmd_vel geometry_msgs/msg/Twist \
"{linear: {x: 0.2}, angular: {z: 0.3}}" -r 10
```

预期：

```text
Gazebo 中机器人前进并旋转
RViz2 中 RobotModel 同步移动
```

## 验收命令

检查 ROS 2 topic：

```bash
ros2 topic list
```

应看到：

```text
/cmd_vel
/odom
/tf
/scan
```

检查 odom：

```bash
ros2 topic echo /odom
```

预期：

```text
header.frame_id: odom
child_frame_id: base_link
pose 随 /cmd_vel 变化
twist 随 /cmd_vel 变化
```

检查 TF：

```bash
ros2 run tf2_ros tf2_echo odom base_link
```

预期：

```text
translation 和 rotation 持续变化
```

检查 LiDAR：

```bash
ros2 topic echo /scan
```

预期：

```text
header.frame_id: laser
angle_min / angle_max / range_min / range_max 正常
ranges 有数据
```

检查 Gazebo 侧 topic：

```bash
gz topic -l
```

预期能看到类似：

```text
/cmd_vel
/odom
/scan
/tf
```

## RViz2 验收

RViz2 中应显示：

```text
Fixed Frame: odom
RobotModel: 正常显示移动底盘
TF: 有 odom -> base_link -> laser
Odometry: 显示 /odom 箭头或轨迹
LaserScan: 显示 /scan 激光点或扫描线
```

如果 LaserScan 不显示，优先检查：

```bash
ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo base_link laser
ros2 run tf2_ros tf2_echo odom laser
```

常见原因：

```text
/scan 没有数据
/scan 的 frame_id 不是 laser
robot_state_publisher 没有发布 base_link -> laser
RViz Fixed Frame 不是 odom
LaserScan display 的 QoS 和 /scan 不匹配
```

## 常见问题

### Gazebo 中机器人不动

检查：

```bash
ros2 topic echo /cmd_vel
gz topic -l
```

可能原因：

```text
/cmd_vel 没有桥接到 Gazebo
DiffDrive 插件没有加载
left_wheel_joint / right_wheel_joint 名称不匹配
wheel_separation 或 wheel_radius 配置错误
模型没有 collision / inertial
```

### RViz2 中 RobotModel 不动

检查：

```bash
ros2 run tf2_ros tf2_echo odom base_link
```

可能原因：

```text
Gazebo 没有发布 /tf
/tf bridge 未启动
RViz Fixed Frame 配置错误
```

### /scan 有数据但 RViz2 不显示

检查：

```bash
ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo odom laser
```

可能原因：

```text
LaserScan frame_id 和 URDF link 名称不一致
缺少 odom -> base_link 或 base_link -> laser TF
RViz LaserScan display QoS 不匹配
```

### /odom 和 /scan 数据不稳定

检查是否同时启动了旧控制节点：

```bash
ros2 node list
```

如果看到：

```text
/mobile_base_controller_node
```

说明旧节点还在运行。第 6 周 Gazebo 验收时应关闭它。

## 第 6 周完成标准

满足以下条件即可认为完成：

```text
Gazebo 中机器人能被 /cmd_vel 驱动
ROS 2 中 /odom 有 Gazebo 仿真里程计
ROS 2 中 /tf 有 odom -> base_link
ROS 2 中 /scan 有 frame_id=laser 的 LaserScan
RViz2 同步显示 RobotModel、TF、Odometry、LaserScan
旧 mobile_base_controller_node 不参与 Gazebo 数据发布
```

