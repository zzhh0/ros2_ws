# 第 7 周：rosbag2 与调试闭环逐步操作手册

本文档用于在当前 Gazebo Sim 移动底盘链路上建立可重复的问题复现、回放和调试流程。

本周目标不只是“能录 bag”，而是形成完整闭环：

```text
运行 Gazebo 链路
  -> 发送 /cmd_vel
  -> 录制 /cmd_vel /odom /tf /scan
  -> 停止实时仿真
  -> rosbag2 回放
  -> RViz2 复现 /odom /tf /scan
  -> 用 rqt_graph / TF / QoS / 日志定位问题
  -> 写入 debug-notes.md
```

关键原则：

```text
调试时必须明确当前数据源来自 Gazebo 实时仿真还是 rosbag2 回放。
不要同时运行 Gazebo 实时发布和 rosbag2 回放同一组 /odom、/tf、/scan。
```

## 0. 执行前确认

### 0.1 当前目标链路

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

第 7 周调试链路：

```text
Gazebo 实时仿真阶段：
  /cmd_vel -> Gazebo -> /odom /tf /scan -> ros2 bag record

rosbag2 回放阶段：
  ros2 bag play -> /cmd_vel /odom /tf /scan -> RViz2
```

### 0.2 本文档使用的路径

工作空间：

```text
/home/zh/work_zh/ros2_ws
```

主要文件：

```text
src/mobile_base_bringup/launch/mobile_base_gazebo.launch.py
src/mobile_base_bringup/launch/mobile_base.launch.py
src/mobile_base_description/urdf/mobile_base.urdf.xacro
src/mobile_base_description/rviz/mobile_base.rviz
```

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

如果当前仓库还没有 `.gitignore`，建议至少忽略：

```gitignore
bags/
*.db3
*.mcap
*.log
```

### 0.3 每个新终端都先执行

后续所有终端都默认先执行这三行：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash
```

如果你的 ROS 发行版不是 Jazzy，把 `jazzy` 换成当前 `$ROS_DISTRO`。

## 1. 安装和检查依赖

### 1.1 安装通用依赖

```bash
sudo apt update
sudo apt install \
  ros-$ROS_DISTRO-rosbag2 \
  ros-$ROS_DISTRO-rosbag2-storage-mcap \
  ros-$ROS_DISTRO-rqt-graph \
  ros-$ROS_DISTRO-tf2-tools \
  ros-$ROS_DISTRO-tf2-ros
```

当前环境是 ROS 2 Jazzy 时执行：

```bash
sudo apt update
sudo apt install \
  ros-jazzy-rosbag2 \
  ros-jazzy-rosbag2-storage-mcap \
  ros-jazzy-rqt-graph \
  ros-jazzy-tf2-tools \
  ros-jazzy-tf2-ros
```

### 1.2 检查工具可用性

```bash
ros2 bag --help
ros2 run rqt_graph rqt_graph --help
ros2 run tf2_tools view_frames --help
ros2 run tf2_ros tf2_echo --help
```

通过标准：

```text
四条命令都能输出帮助信息。
```

如果失败：

```text
1. 确认已经 source /opt/ros/jazzy/setup.bash。
2. 确认 apt 安装命令执行成功。
3. 重新打开终端后再试一次。
```

## 2. 准备本地记录目录

在任意终端执行：

```bash
cd /home/zh/work_zh/ros2_ws
mkdir -p bags
touch debug-notes.md
```

检查：

```bash
test -d bags
test -f debug-notes.md
```

通过标准：

```text
两个 test 命令没有输出错误。
```

## 3. 阶段 A：启动 Gazebo 实时链路

### 3.1 终端 1：启动 Gazebo、bridge 和 RViz2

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

保持这个终端运行，不要关闭。

### 3.2 终端 2：检查 topic

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 topic list
```

通过标准：至少看到以下 topic。

```text
/cmd_vel
/odom
/tf
/scan
```

继续检查节点：

```bash
ros2 node list
```

通过标准：能看到类似节点。

```text
/robot_state_publisher
/ros_gz_bridge
```

实时 Gazebo 链路中不应看到：

```text
/mobile_base_controller_node
```

如果 `/cmd_vel`、`/odom`、`/tf`、`/scan` 缺失：

```text
1. 回到终端 1，看 launch 是否报错。
2. 确认已经 source install/setup.bash。
3. 确认 mobile_base_gazebo.launch.py 正在运行。
```

## 4. 阶段 B：发送运动指令

### 4.1 终端 2：持续发布 /cmd_vel

```bash
ros2 topic pub /cmd_vel geometry_msgs/msg/Twist \
"{linear: {x: 0.2}, angular: {z: 0.3}}" -r 10
```

保持这个命令运行。

通过标准：

```text
Gazebo 中机器人前进并旋转。
RViz2 中 RobotModel、TF、LaserScan 和 Odometry 同步变化。
```

### 4.2 需要停止机器人时执行

先在终端 2 按 `Ctrl+C` 停止持续发布命令，然后执行：

```bash
ros2 topic pub /cmd_vel geometry_msgs/msg/Twist \
"{linear: {x: 0.0}, angular: {z: 0.0}}" -1
```

通过标准：

```text
机器人停止运动。
```

## 5. 阶段 C：录制 rosbag2

### 5.1 终端 3：开始录制

录制前确认终端 1 的 Gazebo 正在运行，终端 2 的 `/cmd_vel` 持续发布命令正在运行。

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

保持录制 20 到 30 秒。

### 5.2 停止录制

在终端 3 按：

```text
Ctrl+C
```

### 5.3 检查录制结果

```bash
ros2 bag info bags/week7_gazebo_debug
```

通过标准：

```text
Topic information 中包含 /cmd_vel、/odom、/tf、/scan。
Message count 均大于 0。
```

如果 `/cmd_vel` message count 为 0：

```text
录制时没有持续发送速度指令。
重新执行阶段 B，再重新录制。
```

如果 `/scan` message count 为 0：

```bash
ros2 topic hz /scan
ros2 topic echo /scan --once
```

判断：

```text
1. 如果 /scan 没有频率，先查 Gazebo LiDAR 或 bridge。
2. 如果 /scan 能 echo，但 bag 中没有，重新录制并确认 /scan 写在 record 命令里。
```

## 6. 阶段 D：停止实时仿真，准备回放

### 6.1 停止实时发布者

按顺序停止：

```text
1. 终端 2 的 /cmd_vel 发布命令：Ctrl+C。
2. 终端 1 的 Gazebo launch：Ctrl+C。
```

### 6.2 确认没有实时仿真残留

```bash
ros2 node list
ros2 topic info /odom --verbose
ros2 topic info /tf --verbose
ros2 topic info /scan --verbose
```

通过标准：

```text
不应再看到 Gazebo 或 ros_gz_bridge 正在发布 /odom、/tf、/scan。
```

如果仍有发布者：

```text
1. 找到对应终端并 Ctrl+C。
2. 必要时关闭残留 launch 终端。
3. 重新执行 ros2 topic info 确认。
```

## 7. 阶段 E：回放 rosbag2 并复现 RViz2 数据

### 7.1 不推荐方式：直接启动旧 mobile_base.launch.py

可以启动：

```bash
ros2 launch mobile_base_bringup mobile_base.launch.py
```

但说明如下：

```text
这个旧 launch 会启动 mobile_base_controller_node。
如果只用于 rosbag2 回放复现，不建议使用它，因为它也会发布 /odom、/tf、/scan。
更推荐使用下面的最小回放方式，只启动 robot_state_publisher 和 RViz2。
```

### 7.2 终端 1：只启动 robot_state_publisher

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 run robot_state_publisher robot_state_publisher \
  --ros-args \
  -p robot_description:="$(xacro src/mobile_base_description/urdf/mobile_base.urdf.xacro)" \
  -p use_sim_time:=true
```

保持此终端运行。

### 7.3 终端 2：启动 RViz2

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

rviz2 -d install/mobile_base_description/share/mobile_base_description/rviz/mobile_base.rviz \
  --ros-args -p use_sim_time:=true
```

保持 RViz2 打开。

### 7.4 终端 3：回放 bag

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 bag play bags/week7_gazebo_debug --clock
```

通过标准：

```text
RViz2 能复现录制时的 /odom、/tf、/scan 数据。
RobotModel 随 /tf 移动。
LaserScan 显示障碍物扫描数据。
```

### 7.5 回放期间检查数据

```bash
ros2 topic hz /odom
ros2 topic hz /scan
ros2 run tf2_ros tf2_echo odom base_link
```

通过标准：

```text
/odom 有频率。
/scan 有频率。
tf2_echo odom base_link 能持续输出 transform。
```

如果 RViz2 没动：

```bash
ros2 topic echo /clock --once
ros2 param get /rviz2 use_sim_time
ros2 topic hz /tf
ros2 topic hz /odom
```

处理：

```text
1. 确认 ros2 bag play 使用了 --clock。
2. 确认 RViz2 use_sim_time 为 true。
3. 确认没有 Gazebo 实时仿真同时发布同名 topic。
```

## 8. 阶段 F：用 rqt_graph 查看节点连接

### 8.1 实时仿真时查看

在 Gazebo 实时仿真运行时执行：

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

观察重点：

```text
/ros_gz_bridge 是否连接 /cmd_vel、/odom、/tf、/scan。
/robot_state_publisher 是否发布 robot_description 相关 TF。
是否存在 /mobile_base_controller_node。
```

### 8.2 rosbag2 回放时查看

在 rosbag2 回放运行时执行：

```bash
rqt_graph
```

观察重点：

```text
/rosbag2_player 是否发布 /cmd_vel、/odom、/tf、/scan。
是否存在第二个 /odom 或 /tf 发布者。
```

### 8.3 命令行辅助确认

```bash
ros2 topic info /odom --verbose
ros2 topic info /tf --verbose
ros2 topic info /scan --verbose
```

通过标准：

```text
实时仿真阶段：发布者应主要来自 Gazebo bridge。
回放阶段：发布者应主要来自 /rosbag2_player。
同一阶段不应出现重复的 /odom 或 /tf 发布者。
```

如果 rqt_graph 看不到完整连接：

```text
1. 点击刷新。
2. 取消隐藏 Debug 或 Leaf topic 的过滤选项。
3. 确认节点正在运行并且 topic 有数据。
```

## 9. 阶段 G：用 TF 工具查看坐标树

### 9.1 查询关键 transform

实时仿真或 bag 回放时执行：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 run tf2_ros tf2_echo odom base_link
ros2 run tf2_ros tf2_echo base_link laser
```

通过标准：

```text
tf2_echo odom base_link 能输出机器人位姿变化。
tf2_echo base_link laser 能输出固定传感器坐标变换。
```

### 9.2 生成 TF 树

```bash
ros2 run tf2_tools view_frames
```

通过标准：

```text
当前目录生成 frames.pdf。
```

预期坐标关系：

```text
odom -> base_link -> laser
base_link -> left_wheel
base_link -> right_wheel
```

### 9.3 常见 TF 异常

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

判断：

```text
1. /tf 没数据：先查 TF 发布者。
2. /scan 有数据但 frame 不存在：查 LaserScan header.frame_id 和 URDF link 名称。
3. odom -> base_link 缺失：查 Gazebo DiffDrive 或 bridge 的 /tf 输出。
```

## 10. 阶段 H：故意制造 frame_id 错误并修复

目标：

```text
让 RViz2 的 LaserScan 或 TF 显示出现可定位的 frame_id 问题，然后恢复。
```

### 10.1 停止当前 launch

执行故障注入前，先停止 Gazebo、RViz2、bag play 等相关终端，避免旧进程干扰判断。

### 10.2 修改 URDF

修改文件：

```text
src/mobile_base_description/urdf/mobile_base.urdf.xacro
```

把 LiDAR 所在 link 名称临时改错。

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

### 10.3 构建并复现问题

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash

colcon build --packages-select mobile_base_description
source install/setup.bash
ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py
```

另开终端验证：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo base_link laser
```

通过标准：

```text
能观察到 /scan 不发布、LaserScan 显示异常，或 base_link -> laser 查询失败中的至少一种。
```

### 10.4 修复

把文件恢复为：

```xml
<link name="laser">
```

重新构建：

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash

colcon build --packages-select mobile_base_description
source install/setup.bash
```

### 10.5 修复验证

重新启动 Gazebo 链路后执行：

```bash
ros2 topic echo /scan --once
ros2 run tf2_ros tf2_echo base_link laser
```

通过标准：

```text
/scan 能收到 LaserScan。
tf2_echo base_link laser 能输出 transform。
RViz2 LaserScan 恢复正常。
```

最后把现象、命令、错误输出和修复方式记录到 `debug-notes.md`。

## 11. 阶段 I：故意制造 QoS 不匹配并记录

目标：

```text
制造一个订阅端和发布端 QoS 不兼容的现象，并用命令行定位。
```

### 11.1 启动实时仿真

确保 Gazebo 实时链路正在运行：

```bash
ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py
```

### 11.2 查看 /scan QoS

```bash
ros2 topic info /scan --verbose
```

判断：

```text
传感器数据通常使用 best effort。
重点看 /scan 发布端的 reliability。
```

### 11.3 故意使用 reliable 订阅

```bash
ros2 topic echo /scan \
  --qos-reliability reliable
```

如果发布端是 best effort，订阅端强制 reliable，可能出现：

```text
收不到数据。
出现 QoS 兼容警告。
```

### 11.4 使用正确 QoS 对照验证

```bash
ros2 topic echo /scan \
  --qos-reliability best_effort
```

或：

```bash
ros2 topic echo /scan \
  --qos-profile sensor_data
```

### 11.5 排查命令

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

## 12. debug-notes.md 模板

把下面内容写入 `debug-notes.md`，并在执行过程中补齐空项。

````md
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
````

## 13. 最终验收流程

按顺序执行以下 7 步。

### 13.1 启动 Gazebo 链路

```bash
cd /home/zh/work_zh/ros2_ws
source /opt/ros/jazzy/setup.bash
source install/setup.bash

ros2 launch mobile_base_bringup mobile_base_gazebo.launch.py
```

### 13.2 发送速度指令

```bash
ros2 topic pub /cmd_vel geometry_msgs/msg/Twist \
"{linear: {x: 0.2}, angular: {z: 0.3}}" -r 10
```

### 13.3 录制 bag

```bash
mkdir -p bags

ros2 bag record \
  -o bags/week7_gazebo_debug \
  /cmd_vel \
  /odom \
  /tf \
  /scan
```

### 13.4 查看 bag 信息

```bash
ros2 bag info bags/week7_gazebo_debug
```

### 13.5 回放 bag

先停止 Gazebo 实时仿真，再执行：

```bash
ros2 bag play bags/week7_gazebo_debug --clock
```

### 13.6 查看图和 TF

```bash
rqt_graph
ros2 run tf2_tools view_frames
ros2 run tf2_ros tf2_echo odom base_link
```

### 13.7 完成调试记录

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

## 14. 常见问题速查

### 14.1 rosbag2 回放时 RViz2 没动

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

### 14.2 /scan 在 RViz2 不显示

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

### 14.3 /tf 有两个发布者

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

### 14.4 rqt_graph 看不到完整连接

处理：

```text
点击刷新。
取消隐藏 Debug 或 Leaf topic 的过滤选项。
确认节点正在运行并且 topic 有数据。
```

## 15. 本周完成清单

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
