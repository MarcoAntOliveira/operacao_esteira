#include <ESP_FlexyStepper.h>
#include <micro_ros_platformio.h>
#include <rcl/rcl.h>
#include <rcl/error_handling.h>
#include <rclc/rclc.h>
#include <std_msgs/msg/float32.h>

const int MOTOR_STEP_PIN = 19;
const int MOTOR_DIRECTION_PIN = 18;

const int MICROSTEP = 16;
const int STEPS_PER_REV = 200 * MICROSTEP;

ESP_FlexyStepper stepper;

rcl_publisher_t publisher;
std_msgs__msg__Float32 msg;
rclc_support_t support;
rcl_allocator_t allocator;
rcl_node_t node;

unsigned long lastPublish = 0;
unsigned long lastMove = 0;
bool forward = true;

void setup()
{
   Serial.begin(115200);
  set_microros_serial_transports(Serial);   // em vez de set_microros_transports()
  
  delay(2000);

  stepper.connectToPins(MOTOR_STEP_PIN, MOTOR_DIRECTION_PIN);
  stepper.setSpeedInStepsPerSecond(1 * STEPS_PER_REV);
  stepper.setAccelerationInStepsPerSecondPerSecond(2 * STEPS_PER_REV);
  stepper.startAsService(1);

  allocator = rcl_get_default_allocator();
  rclc_support_init(&support, 0, NULL, &allocator);
  rclc_node_init_default(&node, "stepper_node", "", &support);
  rclc_publisher_init_default(
    &publisher, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Float32),
    "stepper/velocity_rps");
}

void loop()
{
  unsigned long now = millis();

  if (stepper.motionComplete() && now - lastMove > 1000) {
    stepper.setTargetPositionRelativeInSteps(forward ? STEPS_PER_REV : -STEPS_PER_REV);
    forward = !forward;
    lastMove = now;
  }

  if (now - lastPublish >= 50) {
    // msg.data = stepper.getCurrentVelocityInMillimetersPerSecond() / STEPS_PER_REV;
    msg.data = stepper.getCurrentVelocityInMillimetersPerSecond();
    
    rcl_publish(&publisher, &msg, NULL);
    lastPublish = now;
  }
}