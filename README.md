# 运行环境

- Ubuntu 24.04 + ROS 2 Jazzy
- 依赖安装：`./scripts/setup_jazzy_env.sh`
- 工作区构建：`colcon build --symlink-install`
- 环境加载：
  ```bash
  source /opt/ros/jazzy/setup.bash
  source install/setup.bash
  export GZ_SIM_RESOURCE_PATH=/opt/ros/jazzy/share
  ```
- 主要依赖：`ros-jazzy-desktop`、`ros-jazzy-ros-gz`、`ros-jazzy-gz-ros2-control`、`ros-jazzy-ros2-controllers`、`ros-jazzy-teleop-twist-keyboard`
