#include <algorithm>
  #include <chrono>
  #include <cmath>
  #include <memory>
#include <rclcpp/qos.hpp>
  #include <string>
  #include <vector>

  #include "geometry_msgs/msg/transform_stamped.hpp"
  #include "geometry_msgs/msg/twist.hpp"
  #include "rclcpp/rclcpp.hpp"
  #include "sensor_msgs/msg/joint_state.hpp"
  #include "tf2_ros/transform_broadcaster.h"
  #include "nav_msgs/msg/odometry.hpp"
  #include "sensor_msgs/msg/laser_scan.hpp"

  using namespace std::chrono_literals;

  class MobileBaseControllerNode : public rclcpp::Node
  {
  public:
    MobileBaseControllerNode()
    : Node("mobile_base_controller_node")
    {
      wheel_radius_ = this->declare_parameter<double>("wheel_radius", 0.08);
      wheel_base_ = this->declare_parameter<double>("wheel_base", 0.40);
      max_linear_speed_ = this->declare_parameter<double>("max_linear_speed", 0.5);
      max_angular_speed_ = this->declare_parameter<double>("max_angular_speed", 1.0);

      cmd_vel_sub_ = this->create_subscription<geometry_msgs::msg::Twist>(
        "/cmd_vel",
        10,
        std::bind(&MobileBaseControllerNode::cmd_vel_callback, this, std::placeholders::_1)
      );

      joint_state_pub_ = this->create_publisher<sensor_msgs::msg::JointState>(
        "/joint_states",
        10
      );

      odom_pub_ = this->create_publisher<nav_msgs::msg::Odometry>(
        "/odom",
        10
      );

      scan_pub_ = this->create_publisher<sensor_msgs::msg::LaserScan>(
        "/scan",
        rclcpp::SensorDataQoS()
      );


      tf_broadcaster_ = std::make_unique<tf2_ros::TransformBroadcaster>(*this);

      update_timer_ = this->create_wall_timer(
        20ms,
        std::bind(&MobileBaseControllerNode::update_callback, this)
      );

      status_timer_ = this->create_wall_timer(
        1000ms,
        std::bind(&MobileBaseControllerNode::status_callback, this)
      );

      scan_timer_ = this->create_wall_timer(100ms,std::bind(&MobileBaseControllerNode::publish_scan, this));
      last_update_time_ = this->now();

      RCLCPP_INFO(this->get_logger(), "mobile_base_controller_node started");
      RCLCPP_INFO(
        this->get_logger(),
        "params: wheel_radius=%.3f, wheel_base=%.3f, max_linear_speed=%.3f, max_angular_speed=%.3f",
        wheel_radius_,
        wheel_base_,
        max_linear_speed_,
        max_angular_speed_
      );
    }

  private:
    void cmd_vel_callback(const geometry_msgs::msg::Twist::SharedPtr msg)
    {
      const double raw_linear_x = msg->linear.x;
      const double raw_angular_z = msg->angular.z;

      current_linear_x_ = std::clamp(
        raw_linear_x,
        -max_linear_speed_,
        max_linear_speed_
      );

      current_angular_z_ = std::clamp(
        raw_angular_z,
        -max_angular_speed_,
        max_angular_speed_
      );

      const double left_wheel_linear_speed =
        current_linear_x_ - current_angular_z_ * wheel_base_ / 2.0;

      const double right_wheel_linear_speed =
        current_linear_x_ + current_angular_z_ * wheel_base_ / 2.0;

      left_wheel_angular_speed_ =
        left_wheel_linear_speed / wheel_radius_;

      right_wheel_angular_speed_ =
        right_wheel_linear_speed / wheel_radius_;

      RCLCPP_INFO(
        this->get_logger(),
        "cmd_vel raw linear.x=%.3f angular.z=%.3f | limited linear.x=%.3f angular.z=%.3f",
        raw_linear_x,
        raw_angular_z,
        current_linear_x_,
        current_angular_z_
      );

      RCLCPP_INFO(
        this->get_logger(),
        "wheel speed: left=%.3f rad/s right=%.3f rad/s",
        left_wheel_angular_speed_,
        right_wheel_angular_speed_
      );
    }

    void update_callback()
    {
      const rclcpp::Time now = this->now();
      const double dt = (now - last_update_time_).seconds();
      last_update_time_ = now;

      update_robot_pose(dt);
      update_wheel_positions(dt);
      publish_joint_states(now);
      publish_odom(now);
      publish_odom_tf(now);
    }

    void update_robot_pose(double dt)
    {
      x_ += current_linear_x_ * std::cos(yaw_) * dt;
      y_ += current_linear_x_ * std::sin(yaw_) * dt;
      yaw_ += current_angular_z_ * dt;
    }

    void update_wheel_positions(double dt)
    {
      left_wheel_position_ += left_wheel_angular_speed_ * dt;
      right_wheel_position_ += right_wheel_angular_speed_ * dt;
    }

    void publish_joint_states(const rclcpp::Time & stamp)
    {
      sensor_msgs::msg::JointState msg;
      msg.header.stamp = stamp;

      msg.name = {
        "left_wheel_joint",
        "right_wheel_joint"
      };

      msg.position = {
        left_wheel_position_,
        right_wheel_position_
      };

      msg.velocity = {
        left_wheel_angular_speed_,
        right_wheel_angular_speed_
      };

      joint_state_pub_->publish(msg);
    }

    void publish_odom(const rclcpp::Time & stamp)
    {
      nav_msgs::msg::Odometry msg;

      msg.header.stamp = stamp;
      msg.header.frame_id = "odom";
      msg.child_frame_id = "base_link";

      msg.pose.pose.position.x = x_;
      msg.pose.pose.position.y = y_;
      msg.pose.pose.position.z = 0.0;

      msg.pose.pose.orientation.x = 0.0;
      msg.pose.pose.orientation.y = 0.0;
      msg.pose.pose.orientation.z = std::sin(yaw_ / 2.0);
      msg.pose.pose.orientation.w = std::cos(yaw_ / 2.0);

      msg.twist.twist.linear.x = current_linear_x_;
      msg.twist.twist.linear.y = 0.0;
      msg.twist.twist.angular.z = current_angular_z_;

      odom_pub_->publish(msg);
    }

    void publish_scan()
  {
    sensor_msgs::msg::LaserScan msg;

    msg.header.stamp = this->now();
    msg.header.frame_id = "laser";

    msg.angle_min = -M_PI;
    msg.angle_max = M_PI;
    msg.angle_increment = M_PI / 180.0;

    msg.scan_time = 0.1;
    msg.time_increment = 0.0;

    msg.range_min = 0.12;
    msg.range_max = 5.0;

    const size_t sample_count =
      static_cast<size_t>((msg.angle_max - msg.angle_min) / msg.angle_increment) + 1;

    msg.ranges.resize(sample_count, msg.range_max);
    msg.intensities.resize(sample_count, 0.0);

    for (size_t i = 0; i < sample_count; ++i) {
      const double angle = msg.angle_min + static_cast<double>(i) * msg.angle_increment;

      if (std::abs(angle) < 0.25) {
        msg.ranges[i] = 1.2;
        msg.intensities[i] = 80.0;
      } else if (std::abs(angle - 1.0) < 0.18) {
        msg.ranges[i] = 2.0;
        msg.intensities[i] = 60.0;
      } else if (std::abs(angle + 0.8) < 0.18) {
        msg.ranges[i] = 1.6;
        msg.intensities[i] = 60.0;
      }
    }

    scan_pub_->publish(msg);
  }

    void publish_odom_tf(const rclcpp::Time & stamp)
    {
      geometry_msgs::msg::TransformStamped transform;

      transform.header.stamp = stamp;
      transform.header.frame_id = "odom";
      transform.child_frame_id = "base_link";

      transform.transform.translation.x = x_;
      transform.transform.translation.y = y_;
      transform.transform.translation.z = 0.0;

      transform.transform.rotation.x = 0.0;
      transform.transform.rotation.y = 0.0;
      transform.transform.rotation.z = std::sin(yaw_ / 2.0);
      transform.transform.rotation.w = std::cos(yaw_ / 2.0);

      tf_broadcaster_->sendTransform(transform);
    }

    void status_callback()
    {
      RCLCPP_INFO(
        this->get_logger(),
        "pose: x=%.3f y=%.3f yaw=%.3f | cmd: linear.x=%.3f angular.z=%.3f | wheels: left=%.3f right=%.3f",
        x_,
        y_,
        yaw_,
        current_linear_x_,
        current_angular_z_,
        left_wheel_angular_speed_,
        right_wheel_angular_speed_
      );
    }

    rclcpp::Subscription<geometry_msgs::msg::Twist>::SharedPtr cmd_vel_sub_;
    rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr joint_state_pub_;
    rclcpp::Publisher<nav_msgs::msg::Odometry>::SharedPtr odom_pub_;
    rclcpp::Publisher<sensor_msgs::msg::LaserScan>::SharedPtr scan_pub_;

    std::unique_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;

    rclcpp::TimerBase::SharedPtr update_timer_;
    rclcpp::TimerBase::SharedPtr status_timer_;
    rclcpp::TimerBase::SharedPtr scan_timer_;

    rclcpp::Time last_update_time_;

    double wheel_radius_{0.08};
    double wheel_base_{0.40};
    double max_linear_speed_{0.5};
    double max_angular_speed_{1.0};

    double current_linear_x_{0.0};
    double current_angular_z_{0.0};

    double left_wheel_angular_speed_{0.0};
    double right_wheel_angular_speed_{0.0};

    double left_wheel_position_{0.0};
    double right_wheel_position_{0.0};

    double x_{0.0};
    double y_{0.0};
    double yaw_{0.0};
  };

  int main(int argc, char * argv[])
  {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<MobileBaseControllerNode>());
    rclcpp::shutdown();

    return 0;
  }