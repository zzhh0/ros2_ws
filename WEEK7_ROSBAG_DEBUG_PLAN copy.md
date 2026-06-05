# 第 7 周：rosbag2 与调试闭环落地方案

本文档说明如何在当前 Gazebo Sim 移动底盘链路上建立常用的问题复现、回放和调试流程。

目标是能够录制 `/cmd_vel`、`/odom`、`/tf`、`/scan`，使用 rosbag2 回放复现 RViz2 数据，并通过 rqt_graph、TF 工具、QoS 检查和日志分析定位一次可复现的问题。

## 目标链路

第 6 周 Gazebo 链路：

```text
/cmd_vel
  -> ros_gz_bridge
  -> Gazebo DiffDrive 插件
  -> Gazebo 物理仿真
  -> Gazebo 发布 /odom /tf /scan
  -> ros_gz_bridge
  -> ROS 2 /odom /tf /scan
  -> RViz2 显示 RobotModel / Odometry / LaserScan / TF
```

第 7 周调试闭环：

```text
运行 Gazebo 链路
  -> 发送 /cmd_vel
  -> ros2 bag record 录制关键 topic
  -> 停止仿真
  -> ros2 bag play 回放
  -> RViz2 复现 /odom /tf /scan
  -> 使用 rqt_graph / TF / QoS / 日志定位问题
  -> 记录到 debug-notes.md
```

关键原则：

```text
调试时必须明确当前数据源来自 Gazebo 实时仿真还是 rosbag2 回放。
```

不要同时运行 Gazebo 实时发布和 rosbag2 回放同一组 `/odom`、`/tf`、`/scan`，否则会出现数据源冲突。

## 新增文件

建议新增：

```text
debug-notes.md
bags/
```

说明：

```text
debug-notes.md: 记录 rosbag2、TF、QoS 和日志排查过程。
bags/: 保存本地 rosbag2 录制文件，建议加入 .gitignore，不提交大文件。
```

可选新增：

```text
.gitignore
```

如果当前仓库还没有 `.gitignore`，建议至少忽略：

```gitignore
bags/
*.db3
*.mcap
*.log
```

## 依赖准备

需要以下工具：

```bash
sudo apt update
sudo apt install \
  ros-$ROS_DISTRO-rosbag2 \
  ros-$ROS_DISTRO-rosbag2-storage-mcap \
  ros-$ROS_DISTRO-rqt-graph \
  ros-$ROS_DISTRO-tf2-tools \
  ros-$ROS_DISTRO-tf2-ros
```

当前环境是 ROS 2 Jazzy 时可执行：

```bash
sudo apt update
sudo apt install \
  ros-jazzy-rosbag2 \
  ros-jazzy-rosbag2-storage-mcap \
  ros-jazzy-rqt-graph \
  ros-jazzy-tf2-tools \
  ros-jazzy-tf2-ros
```

检查命令：

```bash
ros2 bag --help
ros2 run rqt_graph rqt_graph --help
ros2 run tf2_tools view_frames --help
ros2 run tf2_ros tf2_echo --help
```

## 阶段 1：启动第 6 周 Gazebo 链路

终端 1：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py
```

如果只想先验证 topic，不启动 RViz2：

```bash
ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py rviz:=false
```

检查 topic：

```bash
ros2 topic list
```

预期至少看到：

```text
/cmd_vel
/odom
/tf
/scan
```

检查节点：

```bash
ros2 node list
```

预期能看到类似：

```text
/robot_state_publisher
/ros_gz_bridge
```

不应看到：

```text
/mobile_base_controller_node
```

## 阶段 2：发送运动指令

终端 2：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 topic pub /cmd_vel geometry_msgs/msg/Twist \
"{linear: {x: 0.2}, angular: {z: 0.3}}" -r 10
```

预期：

```text
Gazebo 中机器人前进并旋转。
RViz2 中 RobotModel、TF、LaserScan 和 Odometry 同步变化。
```

停止机器人：

```bash
ros2 topic pub /cmd_vel geometry_msgs/msg/Twist \
"{linear: {x: 0.0}, angular: {z: 0.0}}" -1
```

## 阶段 3：录制 rosbag2

终端 3：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

mkdir -p bags

ros2 bag record \
  -o bags/week7_gazebo_debug \
  /cmd_vel \
  /odom \
  /tf \
  /scan
```

录制期间保持终端 2 的 `/cmd_vel` 指令运行 20 到 30 秒。

停止录制：

```text
在 ros2 bag record 终端按 Ctrl+C。
```

检查录制结果：

```bash
ros2 bag info bags/week7_gazebo_debug
```

预期：

```text
Topic information 中包含 /cmd_vel、/odom、/tf、/scan。
Message count 均大于 0。
```

如果 `/cmd_vel` message count 为 0，说明录制时没有持续发送速度指令。

如果 `/scan` message count 为 0，优先检查 Gazebo LiDAR 是否正常发布：

```bash
ros2 topic hz /scan
ros2 topic echo /scan --once
```

## 阶段 4：回放 rosbag2 复现 RViz2 数据

先停止 Gazebo launch，避免实时仿真和 bag 回放同时发布 `/odom`、`/tf`、`/scan`。

终端 1 启动 RViz2 和 robot_state_publisher，但不启动 Gazebo：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 launch mobile_base_bringup mobile_base.launch.py
```

说明：

```text
这个旧 launch 会启动 mobile_base_controller_node。
如果只用于 rosbag2 回放复现，不建议使用它，因为它也会发布 /odom、/tf、/scan。
更推荐使用下面的临时最小回放命令，只启动 robot_state_publisher 和 RViz2。
```

推荐回放方式：

终端 1 只启动 robot_state_publisher：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 run robot_state_publisher robot_state_publisher \
  --ros-args \
  -p robot_description:="$(xacro src/mobile_base_description/urdf/mobile_base.urdf.xacro)" \
  -p use_sim_time:=true
```

终端 2 启动 RViz2：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

rviz2 -d install/mobile_base_description/share/mobile_base_description/rviz/mobile_base.rviz \
  --ros-args -p use_sim_time:=true
```

终端 3 回放 bag：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 bag play bags/week7_gazebo_debug --clock
```

预期：

```text
RViz2 能复现录制时的 /odom、/tf、/scan 数据。
RobotModel 随 /tf 移动。
LaserScan 显示障碍物扫描数据。
```

检查回放 topic：

```bash
ros2 topic hz /odom
ros2 topic hz /scan
ros2 run tf2_ros tf2_echo odom base_link
```

## 阶段 5：使用 rqt_graph 查看节点连接

安装依赖后启动：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

rqt_graph
```

或：

```bash
ros2 run rqt_graph rqt_graph
```

实时仿真时重点观察：

```text
/ros_gz_bridge 是否连接 /cmd_vel、/odom、/tf、/scan。
/robot_state_publisher 是否发布 robot_description 相关 TF。
是否存在 /mobile_base_controller_node。
```

rosbag2 回放时重点观察：

```text
/rosbag2_player 是否发布 /cmd_vel、/odom、/tf、/scan。
是否存在第二个 /odom 或 /tf 发布者。
```

命令行辅助检查：

```bash
ros2 topic info /odom --verbose
ros2 topic info /tf --verbose
ros2 topic info /scan --verbose
```

## 阶段 6：使用 TF 工具查看坐标树

实时仿真或 bag 回放时执行：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 run tf2_ros tf2_echo odom base_link
ros2 run tf2_ros tf2_echo base_link laser
```

生成 TF 树：

```bash
ros2 run tf2_tools view_frames
```

预期生成：

```text
frames.pdf
```

预期坐标关系：

```text
odom -> base_link -> laser
base_link -> left_wheel
base_link -> right_wheel
```

常见异常：

```text
Invalid frame ID "odom" passed to canTransform
Frame laser does not exist
No transform from [laser] to [odom]
```

排查顺序：

```bash
ros2 topic echo /tf --once
ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo odom base_link
ros2 run tf2_ros tf2_echo base_link laser
```

## 阶段 7：故意制造 frame_id 错误并修复

目标：

```text
让 RViz2 的 LaserScan 或 TF 显示出现可定位的 frame_id 问题，然后恢复。
```

制造方式：

修改：

```text
src/mobile_base_description/urdf/mobile_base.urdf.xacro
```

将 LiDAR 所在 link 名称临时改错。

原始内容：

```xml
<link name="laser">
```

临时改为：

```xml
<link name="laser_wrong">
```

同时不要修改 Gazebo sensor reference：

```xml
<gazebo reference="laser">
```

预期问题：

```text
xacro 能生成，但 Gazebo 传感器 reference 指向不存在的 link，/scan 可能不发布或 frame 关系缺失。
RViz2 中 LaserScan 显示异常。
tf2_echo base_link laser 失败。
```

验证命令：

```bash
colcon build --packages-select mobile_base_description
source install/setup.bash
ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py
ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo base_link laser
```

修复方式：

```xml
<link name="laser">
```

重新构建：

```bash
colcon build --packages-select mobile_base_description
source install/setup.bash
```

修复验证：

```bash
ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo base_link laser
```

将现象、命令、错误输出和修复方式记录到 `debug-notes.md`。

## 阶段 8：故意制造 QoS 不匹配并记录排查过程

目标：

```text
制造一个订阅端和发布端 QoS 不兼容的现象，并用命令行定位。
```

推荐制造方式：

实时仿真运行后，查看 `/scan` QoS：

```bash
ros2 topic info /scan --verbose
```

通常传感器数据使用 best effort。故意使用 reliable 订阅方式 echo：

```bash
ros2 topic echo /scan \
  --qos-reliability reliable
```

如果发布端是 best effort，订阅端强制 reliable，可能出现收不到数据或 QoS 兼容警告。

对照命令：

```bash
ros2 topic echo /scan \
  --qos-reliability best_effort
```

或直接使用 sensor data QoS：

```bash
ros2 topic echo /scan \
  --qos-profile sensor_data
```

排查命令：

```bash
ros2 topic info /scan --verbose
ros2 topic hz /scan
ros2 topic echo /scan --qos-profile sensor_data --once
```

记录要点：

```text
1. 问题现象：使用 reliable 订阅 /scan 时收不到数据或出现 QoS 警告。
2. 定位命令：ros2 topic info /scan --verbose。
3. 根因：发布端和订阅端 reliability QoS 不兼容。
4. 修复方式：订阅端使用 best_effort 或 sensor_data QoS。
5. 验证结果：ros2 topic echo /scan --qos-profile sensor_data --once 能收到 LaserScan。
```

## debug-notes.md 模板

新建：

```text
debug-notes.md
```

建议内容：

```md
# Debug Notes

## 环境

- ROS_DISTRO: jazzy
- Gazebo Sim: 8.11.0
- Workspace: /home/zh/work_zh/ros2_ws
- Launch: ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py

## Rosbag2 录制

### 命令

```bash
ros2 bag record -o bags/week7_gazebo_debug /cmd_vel /odom /tf /scan
```

### 结果

- Bag 路径:
- 录制时长:
- /cmd_vel message count:
- /odom message count:
- /tf message count:
- /scan message count:

### ros2 bag info 摘要

```text
粘贴 ros2 bag info bags/week7_gazebo_debug 的关键输出。
```

## Rosbag2 回放

### 命令

```bash
ros2 bag play bags/week7_gazebo_debug --clock
```

### RViz2 复现结果

- RobotModel:
- Odometry:
- LaserScan:
- TF:

## rqt_graph 观察

- 实时仿真时观察到的节点:
- rosbag2 回放时观察到的节点:
- 是否存在重复发布者:

## TF 问题演练

### 故障注入

- 修改文件:
- 修改内容:

### 问题现象

```text
粘贴 RViz2 或命令行错误。
```

### 定位过程

```bash
ros2 topic echo /tf --once
ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo base_link laser
```

### 根因

- frame_id 或 link 名称不一致。

### 修复

- 恢复正确 link/frame 名称。

### 验证

```bash
ros2 run tf2_ros tf2_echo base_link laser
ros2 topic echo /scan --once
```

## QoS 问题演练

### 故障注入

```bash
ros2 topic echo /scan --qos-reliability reliable
```

### 问题现象

- 是否收到数据:
- 是否出现 QoS 警告:

### 定位过程

```bash
ros2 topic info /scan --verbose
ros2 topic hz /scan
```

### 根因

- 发布端和订阅端 reliability QoS 不兼容。

### 修复

```bash
ros2 topic echo /scan --qos-profile sensor_data --once
```

### 验证

- 能收到 LaserScan:

## 结论

- 本周掌握的调试闭环:
- 后续可改进项:
```

## 验收流程

### 1. 启动 Gazebo 链路

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py
```

### 2. 发送速度指令

```bash
ros2 topic pub /cmd_vel geometry_msgs/msg/Twist \
"{linear: {x: 0.2}, angular: {z: 0.3}}" -r 10
```

### 3. 录制 bag

```bash
mkdir -p bags

ros2 bag record \
  -o bags/week7_gazebo_debug \
  /cmd_vel \
  /odom \
  /tf \
  /scan
```

### 4. 查看 bag 信息

```bash
ros2 bag info bags/week7_gazebo_debug
```

### 5. 回放 bag

```bash
ros2 bag play bags/week7_gazebo_debug --clock
```

### 6. 查看图和 TF

```bash
rqt_graph
ros2 run tf2_tools view_frames
ros2 run tf2_ros tf2_echo odom base_link
```

### 7. 完成调试记录

```bash
test -f debug-notes.md
```

验收标准：

```text
1. ros2 bag record /cmd_vel /odom /tf /scan 能成功录制。
2. ros2 bag play <bag_dir> 能回放。
3. RViz2 能从 rosbag2 回放中复现 /odom、/tf、/scan。
4. rqt_graph 能说明节点和 topic 连接关系。
5. TF 工具能说明 odom -> base_link -> laser 坐标关系。
6. debug-notes.md 记录至少一次 TF 或 QoS 问题的定位过程。
```

## 常见问题

### rosbag2 回放时 RViz2 没动

检查：

```bash
ros2 topic echo /clock --once
ros2 param get /rviz2 use_sim_time
ros2 topic hz /tf
ros2 topic hz /odom
```

处理：

```text
使用 ros2 bag play <bag_dir> --clock。
确保 RViz2 使用 use_sim_time:=true。
确保没有 Gazebo 实时仿真同时发布同名 topic。
```

### /scan 在 RViz2 不显示

检查：

```bash
ros2 topic echo /scan --once
ros2 topic info /scan --verbose
ros2 run tf2_ros tf2_echo odom laser
```

处理：

```text
确认 LaserScan 的 header.frame_id 存在于 TF 树。
确认 RViz2 Fixed Frame 设置为 odom 或 base_link。
确认 QoS 使用 sensor_data 或 best_effort。
```

### /tf 有两个发布者

检查：

```bash
ros2 topic info /tf --verbose
ros2 node list
```

处理：

```text
不要同时启动 mobile_base_gazebo.launch.py 和 mobile_base.launch.py。
不要在 Gazebo 实时运行时同时 ros2 bag play 同一组 /tf。
```

### rqt_graph 看不到完整连接

处理：

```text
点击刷新。
取消隐藏 Debug 或 Leaf topic 的过滤选项。
确认节点正在运行并且 topic 有数据。
```

## 本周完成清单

```text
[ ] Gazebo 链路启动成功。
[ ] /cmd_vel 能驱动机器人运动。
[ ] /odom 有位姿和速度数据。
[ ] /tf 能查询 odom -> base_link。
[ ] /scan 有 LaserScan 数据。
[ ] ros2 bag record 录制四个 topic。
[ ] ros2 bag info 能看到四个 topic 的 message count。
[ ] ros2 bag play 能回放。
[ ] RViz2 能复现回放数据。
[ ] rqt_graph 截图或记录完成。
[ ] view_frames 生成 frames.pdf。
[ ] 完成一次 frame_id 错误制造和修复。
[ ] 完成一次 QoS 不匹配制造和修复。
[ ] debug-notes.md 编写完成。
```
