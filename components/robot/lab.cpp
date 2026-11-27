#include "lab.hpp"
#include <algorithm>
#include <cmath>
namespace teo {
bool Lab::real(int d) const {return config.mode==LabMode::Hardware || (config.mode==LabMode::Hybrid && config.devices[d].real);}
bool Lab::available(int d) const {return d>=0 && d<device_count && config.devices[d].enabled && (real(d)?real_backend:static_cast<const HardwareBackend&>(virtual_backend)).available(d);}
bool Lab::validate(const LabConfig& c,std::string& error) {
 if(c.mode!=LabMode::Simulation && c.mode!=LabMode::Hybrid && c.mode!=LabMode::Hardware){error="Invalid mode";return false;}
 std::array<bool,49> used{};
 for(const auto& d:c.devices) for(int p:d.pins) {
  // Conservative S3 N16R8 whitelist: no flash/PSRAM, strapping, native USB,
  // UART console, or GPIO46 input-only. Unknown PCB routing remains unverified.
  if(p==-1)continue;
  if(!((p>=1&&p<=18)||(p>=21&&p<=21)||(p>=38&&p<=42)||(p>=47&&p<=48))){error="GPIO reserved/unsupported";return false;}
  if(d.enabled){if(used[p]){error="GPIO conflict (shared buses not supported in this preview)";return false;}used[p]=true;}
 }
 return true;
}
void Lab::configure(const LabConfig& c){stop("configuration_changed");config=c;}
void Lab::stop(const std::string& why){for(auto& w:wheels){w.pwm=0;w.speed=0;}deadline=0;reason=why;}
bool Lab::drive(const std::array<int,4>& pwm,int64_t now){
 for(int p:pwm)if(p < -100 || p>100){stop("invalid_pwm");return false;}
 if(std::all_of(pwm.begin(),pwm.end(),[](int p){return p==0;})){stop("user_stop");return true;}
 if(estop){stop("emergency_latched");return false;}
 for(int d:{3,4,5,6,7,8,9,10,11,12,13,15})if(!available(d)){stop("device_unavailable");return false;}
 if(!std::isfinite(input.distance)||!std::isfinite(input.battery)||!input.line||input.distance<20||input.battery<10){stop("sensor_safety_stop");return false;}
 for(float g:input.gain)if(!std::isfinite(g)||g<0||g>2){stop("invalid_motor_gain");return false;}
 for(int i=0;i<4;i++)wheels[i].pwm=pwm[i];
 deadline=now+1500000;reason="virtual_motion";return true;
}
void Lab::tick(int64_t now){
 float dt=last_step?std::clamp(float(now-last_step)/1000000.f,0.f,0.25f):0;
 last_step=now;
 if(deadline && now>=deadline)stop("command_timeout");
 if(!input.line||!std::isfinite(input.distance)||input.distance<20||!std::isfinite(input.battery)||input.battery<10)stop("sensor_safety_stop");
 for(int i=0;i<4;i++){
  auto& w=wheels[i];
  if(!available(i+3)||!available(7)||!available(8)){stop("device_unavailable");break;}
  w.speed=virtual_backend.speed(w.pwm,input.gain[i]);
  w.ticks+=w.speed*dt*2;
 }
 // Deliberately illustrative kinematics, never physical localization.
 if(available(11)&&!real(11)) input.yaw=std::remainder(input.yaw+((wheels[1].speed+wheels[3].speed)-(wheels[0].speed+wheels[2].speed))*dt*0.25f,360.f);
}
void Lab::emergency(){estop=true;stop("emergency_latched");}
void Lab::reset_emergency(){stop("emergency_reset_stopped");estop=false;}
}
