  #include <algorithm>
  #include <chrono>
  #include <memory>
  #include <string>
  #include <vector>

  #include "geometry_msgs/msg/twist.hpp"
  #include "rclcpp/rclcpp.hpp"
  #include "sensor_msgs/msg/joint_state.hpp"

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

      joint_state_timer_ = this->create_wall_timer(
        20ms,
        std::bind(&MobileBaseControllerNode::joint_state_timer_callback, this)
      );

      status_timer_ = this->create_wall_timer(
        1000ms,
        std::bind(&MobileBaseControllerNode::status_timer_callback, this)
      );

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

      const double linear_x = std::clamp(
        raw_linear_x,
        -max_linear_speed_,
        max_linear_speed_
      );

      const double angular_z = std::clamp(
        raw_angular_z,
        -max_angular_speed_,
        max_angular_speed_
      );

      const double left_wheel_linear_speed =
        linear_x - angular_z * wheel_base_ / 2.0;

      const double right_wheel_linear_speed =
        linear_x + angular_z * wheel_base_ / 2.0;

      left_wheel_angular_speed_ =
        left_wheel_linear_speed / wheel_radius_;

      right_wheel_angular_speed_ =
        right_wheel_linear_speed / wheel_radius_;

      current_linear_x_ = linear_x;
      current_angular_z_ = angular_z;

      RCLCPP_INFO(
        this->get_logger(),
        "cmd_vel raw linear.x=%.3f angular.z=%.3f | limited linear.x=%.3f angular.z=%.3f",
        raw_linear_x,
        raw_angular_z,
        linear_x,
        angular_z
      );

      RCLCPP_INFO(
        this->get_logger(),
        "wheel speed: left=%.3f rad/s right=%.3f rad/s",
        left_wheel_angular_speed_,
        right_wheel_angular_speed_
      );
    }

    void joint_state_timer_callback()
    {
      const rclcpp::Time now = this->now();
      const double dt = (now - last_update_time_).seconds();
      last_update_time_ = now;

      left_wheel_position_ += left_wheel_angular_speed_ * dt;
      right_wheel_position_ += right_wheel_angular_speed_ * dt;

      sensor_msgs::msg::JointState joint_state_msg;
      joint_state_msg.header.stamp = now;
      joint_state_msg.name = {
        "left_wheel_joint",
        "right_wheel_joint"
      };
      joint_state_msg.position = {
        left_wheel_position_,
        right_wheel_position_
      };
      joint_state_msg.velocity = {
        left_wheel_angular_speed_,
        right_wheel_angular_speed_
      };

      joint_state_pub_->publish(joint_state_msg);
    }

    void status_timer_callback()
    {
      RCLCPP_INFO(
        this->get_logger(),
        "base state: linear.x=%.3f m/s angular.z=%.3f rad/s | left_wheel=%.3f rad/s right_wheel=%.3f rad/s",
        current_linear_x_,
        current_angular_z_,
        left_wheel_angular_speed_,
        right_wheel_angular_speed_
      );
    }

    rclcpp::Subscription<geometry_msgs::msg::Twist>::SharedPtr cmd_vel_sub_;
    rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr joint_state_pub_;

    rclcpp::TimerBase::SharedPtr joint_state_timer_;
    rclcpp::TimerBase::SharedPtr status_timer_;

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
  };

  int main(int argc, char * argv[])
  {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<MobileBaseControllerNode>());
    rclcpp::shutdown();

    return 0;
  }