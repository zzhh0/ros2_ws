#include <algorithm>
#include <chrono>
#include <memory>
#include <rclcpp/timer.hpp>

#include "rclcpp/rclcpp.hpp"

using namespace std::chrono_literals;

class MobileBaseControllerNode : public rclcpp::Node
{
public:
  MobileBaseControllerNode()
  : Node("mobile_base_controller_node")
{
    timer_ = this->create_wall_timer(1000ms,std::bind(&MobileBaseControllerNode::timer_callback, this));
    RCLCPP_INFO(this->get_logger(), "mobile_base_controller node started...");    
}


private:
    void timer_callback()
    {
        RCLCPP_INFO(this->get_logger(), "mobile base controller running...");
    }
    rclcpp::TimerBase::SharedPtr timer_;
};


int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<MobileBaseControllerNode>());
  rclcpp::shutdown();
  return 0;
}