#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/joy.hpp"
#include "geometry_msgs/msg/twist.hpp"
#include "std_msgs/msg/bool.hpp"
#include "std_msgs/msg/string.hpp"

using namespace std::chrono_literals;
using std::placeholders::_1;

class JoyController : public rclcpp::Node
{
public:
  JoyController() : Node("joy_controller")
  {
    
    axis_x_     = declare_parameter<int>("axis_x", 1);      // stick kiri vertikal
    axis_y_     = declare_parameter<int>("axis_y", 0);      // stick kiri horizontal
    axis_depth_ = declare_parameter<int>("axis_depth", 3);  // stick kanan vertikal
    axis_yaw_   = declare_parameter<int>("axis_yaw", 2);    // stick kanan horizontal

    // D-pad 
    dpad_as_buttons_ = declare_parameter<bool>("dpad_as_buttons", true);
    axis_dpad_x_     = declare_parameter<int>("axis_dpad_x", 6);
    axis_dpad_y_     = declare_parameter<int>("axis_dpad_y", 7);
    btn_dpad_up_     = declare_parameter<int>("btn_dpad_up", 11);
    btn_dpad_down_   = declare_parameter<int>("btn_dpad_down", 12);
    btn_dpad_left_   = declare_parameter<int>("btn_dpad_left", 13);
    btn_dpad_right_  = declare_parameter<int>("btn_dpad_right", 14);

    //tombol 
    btn_arm_    = declare_parameter<int>("btn_arm", 6);     // Start
    btn_disarm_ = declare_parameter<int>("btn_disarm", 4);  // Back
    btn_mode_   = declare_parameter<int>("btn_mode", 3);    // Y

    //deadzone dan timeout 
    deadzone_    = declare_parameter<double>("deadzone", 0.1);
    joy_timeout_ = declare_parameter<double>("joy_timeout", 0.5);

    //Publisher
    
    auto latched = rclcpp::QoS(1).reliable().transient_local();
    cmd_pub_  = create_publisher<geometry_msgs::msg::Twist>("/cmd_vel", 10);
    arm_pub_  = create_publisher<std_msgs::msg::Bool>("/arm", latched);
    mode_pub_ = create_publisher<std_msgs::msg::String>("/control_mode", latched);

    //Subscriber dan timer 
    joy_sub_ = create_subscription<sensor_msgs::msg::Joy>(
      "/joy", 10, std::bind(&JoyController::joyCallback, this, _1));
    watchdog_timer_ = create_wall_timer(
      100ms, std::bind(&JoyController::watchdog, this));

    publishArm();
    publishMode();
    RCLCPP_INFO(get_logger(), "Siap (DISARMED). Tekan Start untuk ARM.");
  }

private:
 
  static double rawAxis(const sensor_msgs::msg::Joy & msg, int idx)
  {
    if (idx < 0 || idx >= static_cast<int>(msg.axes.size())) return 0.0;
    return msg.axes[idx];
  }

  static bool button(const sensor_msgs::msg::Joy & msg, int idx)
  {
    if (idx < 0 || idx >= static_cast<int>(msg.buttons.size())) return false;
    return msg.buttons[idx] == 1;
  }

  // Nilai stick dengan deadzone: gerakan kecil di tengah dianggap 0
  double axis(const sensor_msgs::msg::Joy & msg, int idx) const
  {
    const double v = rawAxis(msg, idx);
    return std::fabs(v) < deadzone_ ? 0.0 : v;
  }

  // true hanya saat tombol BARU ditekan (bukan saat ditahan)
  static bool pressed(const sensor_msgs::msg::Joy & msg, int idx, bool & prev)
  {
    const bool now_pressed = button(msg, idx);
    const bool is_edge = now_pressed && !prev;
    prev = now_pressed;
    return is_edge;
  }

  void dpad(const sensor_msgs::msg::Joy & msg, double & roll, double & pitch) const
  {
    if (dpad_as_buttons_) {
      pitch = (button(msg, btn_dpad_up_) ? 1.0 : 0.0) - (button(msg, btn_dpad_down_) ? 1.0 : 0.0);
      roll  = (button(msg, btn_dpad_right_) ? 1.0 : 0.0) - (button(msg, btn_dpad_left_) ? 1.0 : 0.0);
    } else {
      pitch = rawAxis(msg, axis_dpad_y_);
      roll  = -rawAxis(msg, axis_dpad_x_);   // axis kiri bernilai +1
    }
  }

  // ------------------------- Callback joystick -------------------------
  void joyCallback(const sensor_msgs::msg::Joy::SharedPtr msg)
  {
    last_joy_time_ = now();
    have_joy_ = true;

    // Tombol
    if (pressed(*msg, btn_arm_, prev_arm_))       setArmed(true);
    if (pressed(*msg, btn_disarm_, prev_disarm_)) setArmed(false);
    if (pressed(*msg, btn_mode_, prev_mode_))     nextMode();

    
    geometry_msgs::msg::Twist cmd;
    if (armed_) {
      double roll, pitch;
      dpad(*msg, roll, pitch);

      cmd.linear.x  = axis(*msg, axis_x_);       // maju  / mundur 
      cmd.linear.y  = axis(*msg, axis_y_);       // geser kiri  / kanan 
      cmd.linear.z  = axis(*msg, axis_depth_);   // naik  / turun 
      cmd.angular.z = axis(*msg, axis_yaw_);     // putar kiri  / kanan 
      cmd.angular.x = roll;                      // roll 
      cmd.angular.y = pitch;                     // pitch 
    }
    cmd_pub_->publish(cmd);
  }

  // berhenti
  void watchdog()
  {
    if (!have_joy_ || !armed_) return;
    if ((now() - last_joy_time_).seconds() > joy_timeout_) {
      RCLCPP_WARN(get_logger(), "Sinyal /joy hilang > %.1f s, DISARM.", joy_timeout_);
      setArmed(false);
      cmd_pub_->publish(geometry_msgs::msg::Twist());
    }
  }

  
  void setArmed(bool state)
  {
    if (armed_ == state) return;
    armed_ = state;
    publishArm();
    RCLCPP_INFO(get_logger(), armed_ ? "ARMED" : "DISARMED");
  }

  void nextMode()
  {
    mode_idx_ = (mode_idx_ + 1) % modes_.size();
    publishMode();
    RCLCPP_INFO(get_logger(), "Mode: %s", modes_[mode_idx_].c_str());
  }

  void publishArm()
  {
    std_msgs::msg::Bool m;
    m.data = armed_;
    arm_pub_->publish(m);
  }

  void publishMode()
  {
    std_msgs::msg::String m;
    m.data = modes_[mode_idx_];
    mode_pub_->publish(m);
  }

  
  int axis_x_, axis_y_, axis_depth_, axis_yaw_;
  int axis_dpad_x_, axis_dpad_y_;
  int btn_dpad_up_, btn_dpad_down_, btn_dpad_left_, btn_dpad_right_;
  int btn_arm_, btn_disarm_, btn_mode_;
  bool dpad_as_buttons_;
  double deadzone_, joy_timeout_;

  const std::vector<std::string> modes_{"MANUAL", "STABILIZE", "DEPTH_HOLD"};
  size_t mode_idx_{0};
  bool armed_{false};
  bool have_joy_{false};
  bool prev_arm_{false}, prev_disarm_{false}, prev_mode_{false};
  rclcpp::Time last_joy_time_{0, 0, RCL_ROS_TIME};

  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_pub_;
  rclcpp::Publisher<std_msgs::msg::Bool>::SharedPtr arm_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr mode_pub_;
  rclcpp::Subscription<sensor_msgs::msg::Joy>::SharedPtr joy_sub_;
  rclcpp::TimerBase::SharedPtr watchdog_timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<JoyController>());
  rclcpp::shutdown();
  return 0;
}
