#pragma once
#include <array>
#include <string>
#include <cstdint>
namespace teo {
enum class LabMode { Simulation, Hybrid, Hardware };
struct DeviceConfig { bool enabled=true, real=false; std::array<int,8> pins{{-1,-1,-1,-1,-1,-1,-1,-1}}; };
inline constexpr const char* device_names[]={"mic","speaker","tft","motor_fl","motor_fr","motor_rl","motor_rr","driver_left","driver_right","line_front","line_rear","imu","encoder","sonar","servo","power","yoosee"};
inline constexpr int device_count=17;
struct LabConfig { LabMode mode=LabMode::Simulation; std::array<DeviceConfig,device_count> devices; };
struct LabInputs { float distance=100, yaw=0, battery=100; bool line=true; std::array<float,4> gain{{1,1,1,1}}; };
struct Wheel { int pwm=0; float speed=0, ticks=0; };
// Backend boundary: controller never writes GPIO. Real adapters must explicitly
// report availability, and cannot silently fall back to fabricated samples.
class HardwareBackend {
public:
 virtual ~HardwareBackend()=default;
 virtual bool available(int device) const=0;
 virtual float speed(int pwm,float gain) const=0;
};
class VirtualBackend final:public HardwareBackend {
public:
 bool available(int) const override {return true;}
 float speed(int pwm,float gain) const override {return pwm*gain;}
};
class UnavailableBackend final:public HardwareBackend {
public:
 bool available(int) const override {return false;}
 float speed(int,float) const override {return 0;}
};
class Lab {
 VirtualBackend virtual_backend;
 UnavailableBackend real_backend;
 int64_t deadline=0,last_step=0;
public:
 LabConfig config;
 LabInputs input;
 std::array<Wheel,4> wheels;
 bool estop=false;
 std::string reason="boot_stopped", expression="(^_^)";
 bool real(int device) const;
 bool available(int device) const;
 static bool validate(const LabConfig&,std::string& error);
 void configure(const LabConfig&);
 void stop(const std::string& why);
 bool drive(const std::array<int,4>& pwm,int64_t now);
 void tick(int64_t now);
 void emergency();
 void reset_emergency();
};
}
