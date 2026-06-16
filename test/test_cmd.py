import rclpy
from rclpy.node import Node
from geometry_msgs.msg import TwistStamped

class CmdVelPubTest(Node):
    def __init__(self):
        super().__init__('cmd_vel_pub_test')
        # 确认这里的话题名与你 info 查出来的一致
        self.pub = self.create_publisher(TwistStamped, '/diff_drive_controller/cmd_vel', 10)
        self.timer = self.create_timer(0.1, self.timer_callback) # 10Hz 发送频率

    def timer_callback(self):
        msg = TwistStamped()
        
        # 核心：获取当前实时系统时间并打入时间戳！
        msg.header.stamp = self.get_clock().now().to_msg()
        msg.header.frame_id = 'base_link'
        
        # 设定速度
        msg.twist.linear.x = 0.5
        msg.twist.angular.z = 0.5
        
        self.pub.publish(msg)
        self.get_logger().info(f'已发送带最新时间戳的指令: V_x={msg.twist.linear.x}')

def main(args=None):
    rclpy.init(args=args)
    node = CmdVelPubTest()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()

if __name__ == '__main__':
    main()