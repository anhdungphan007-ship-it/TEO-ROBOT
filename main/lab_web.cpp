#include "teo.hpp"
#include "cJSON.h"
#include "esp_timer.h"
#include <cmath>
#include <cstring>
teo::Lab lab;
static const char* modes[]={"simulation","hybrid","hardware"};
static bool integer(cJSON* v,int lo,int hi){return cJSON_IsNumber(v)&&std::isfinite(v->valuedouble)&&v->valuedouble==v->valueint&&v->valueint>=lo&&v->valueint<=hi;}
static bool numeric(cJSON* v,float lo,float hi){return cJSON_IsNumber(v)&&std::isfinite(v->valuedouble)&&v->valuedouble>=lo&&v->valuedouble<=hi;}
static bool parse_config(cJSON* o,teo::LabConfig& c,std::string& error){
 auto* m=cJSON_GetObjectItem(o,"mode");
 if(!cJSON_IsString(m)){error="Missing mode";return false;}
 int mode=-1;for(int i=0;i<3;i++)if(!strcmp(m->valuestring,modes[i]))mode=i;
 if(mode<0){error="Invalid mode";return false;}c.mode=static_cast<teo::LabMode>(mode);
 auto* ds=cJSON_GetObjectItem(o,"devices");
 if(!cJSON_IsArray(ds)||cJSON_GetArraySize(ds)!=teo::device_count){error="Expected complete device configuration";return false;}
 for(int i=0;i<teo::device_count;i++){
  auto* d=cJSON_GetArrayItem(ds,i);auto* en=cJSON_GetObjectItem(d,"enabled");auto* real=cJSON_GetObjectItem(d,"real");auto* pins=cJSON_GetObjectItem(d,"pins");
  if(!cJSON_IsBool(en)||!cJSON_IsBool(real)||!cJSON_IsArray(pins)||cJSON_GetArraySize(pins)!=8){error="Invalid device config";return false;}
  c.devices[i].enabled=cJSON_IsTrue(en);c.devices[i].real=cJSON_IsTrue(real);
  for(int j=0;j<8;j++){auto* p=cJSON_GetArrayItem(pins,j);if(!integer(p,-1,48)){error="Invalid GPIO";return false;}c.devices[i].pins[j]=p->valueint;}
 }
 return teo::Lab::validate(c,error);
}
void lab_load(){
 auto* o=cJSON_Parse(load_data("lab_config","{}").c_str());teo::LabConfig c;std::string error;
 if(parse_config(o,c,error))lab.configure(c);
 cJSON_Delete(o);lab.stop("boot_stopped");
}
cJSON* lab_state(){
 auto* o=cJSON_CreateObject();cJSON_AddStringToObject(o,"mode",modes[static_cast<int>(lab.config.mode)]);
 cJSON_AddBoolToObject(o,"estop",lab.estop);cJSON_AddStringToObject(o,"reason",lab.reason.c_str());
 cJSON_AddStringToObject(o,"ai","not_integrated");cJSON_AddStringToObject(o,"expression",lab.expression.c_str());
 cJSON_AddStringToObject(o,"hardware","real adapters unavailable; all GPIO outputs locked");
 auto* ds=cJSON_AddArrayToObject(o,"devices");
 for(int i=0;i<teo::device_count;i++){
  auto* d=cJSON_CreateObject();cJSON_AddItemToArray(ds,d);
  cJSON_AddStringToObject(d,"id",teo::device_names[i]);cJSON_AddBoolToObject(d,"enabled",lab.config.devices[i].enabled);
  cJSON_AddBoolToObject(d,"real",lab.config.devices[i].real);cJSON_AddBoolToObject(d,"effective_real",lab.real(i));
  cJSON_AddStringToObject(d,"state",!lab.config.devices[i].enabled?"disabled":lab.real(i)?"unavailable":"virtual");
  auto* ps=cJSON_AddArrayToObject(d,"pins");for(int p:lab.config.devices[i].pins)cJSON_AddItemToArray(ps,cJSON_CreateNumber(p));
 }
 auto* ws=cJSON_AddArrayToObject(o,"wheels");
 for(auto& w:lab.wheels){auto* v=cJSON_CreateObject();cJSON_AddItemToArray(ws,v);cJSON_AddNumberToObject(v,"pwm",w.pwm);cJSON_AddNumberToObject(v,"speed",w.speed);cJSON_AddNumberToObject(v,"ticks",w.ticks);}
 cJSON_AddNumberToObject(o,"distance",lab.input.distance);cJSON_AddBoolToObject(o,"line",lab.input.line);
 cJSON_AddNumberToObject(o,"yaw",lab.input.yaw);cJSON_AddNumberToObject(o,"battery",lab.input.battery);
 auto* gs=cJSON_AddArrayToObject(o,"gain");for(float g:lab.input.gain)cJSON_AddItemToArray(gs,cJSON_CreateNumber(g));
 return o;
}
bool lab_request(cJSON* o,std::string& message){
 auto* a=cJSON_GetObjectItem(o,"action");if(!cJSON_IsString(a)){message="Missing action";return false;}
 std::string action=a->valuestring;
 if(action=="config"){
  teo::LabConfig c;
  if(!parse_config(o,c,message))return false;
  lab.stop("configuration_pending");robot.stop();simulation_deadline=0;
  // Persist only validated configuration, never motion or virtual readings.
  char* p=cJSON_PrintUnformatted(o);bool saved=p&&save_data("lab_config",p);cJSON_free(p);
  if(!saved){message="NVS save failed; motors stopped";return false;}
  lab.configure(c);message="Configuration saved; stopped. Real drivers remain unavailable.";return true;
 }
 if(action=="estop"){lab.emergency();robot.stop();simulation_deadline=0;message="EMERGENCY STOP latched";return true;}
 if(action=="reset"){lab.reset_emergency();message="Emergency cleared; remains stopped";return true;}
 if(action=="stop"){lab.stop("user_stop");robot.stop();simulation_deadline=0;message="Stopped";return true;}
 if(action=="drive"){
  auto* ps=cJSON_GetObjectItem(o,"pwm");std::array<int,4> pwm{};
  if(!cJSON_IsArray(ps)||cJSON_GetArraySize(ps)!=4){lab.stop("invalid_pwm");message="Four PWM values required";return false;}
  for(int i=0;i<4;i++){auto* p=cJSON_GetArrayItem(ps,i);if(!integer(p,-100,100)){lab.stop("invalid_pwm");message="PWM must be integer -100..100";return false;}pwm[i]=p->valueint;}
  bool ok=lab.drive(pwm,esp_timer_get_time());message=lab.reason;return ok;
 }
 if(action=="inputs"){
  auto* dist=cJSON_GetObjectItem(o,"distance");auto* yaw=cJSON_GetObjectItem(o,"yaw");auto* bat=cJSON_GetObjectItem(o,"battery");auto* line=cJSON_GetObjectItem(o,"line");auto* gain=cJSON_GetObjectItem(o,"gain");
  if(!numeric(dist,0,500)||!numeric(yaw,-180,180)||!numeric(bat,0,100)||!cJSON_IsBool(line)||!cJSON_IsArray(gain)||cJSON_GetArraySize(gain)!=4){message="Invalid virtual sensor values";return false;}
  for(int i=0;i<4;i++)if(!numeric(cJSON_GetArrayItem(gain,i),0,2)){message="Invalid motor gain";return false;}
  if(lab.real(9)||lab.real(10)||lab.real(11)||lab.real(13)||lab.real(15)){message="Cannot inject virtual values into selected real sensors";return false;}
  lab.input.distance=dist->valuedouble;lab.input.yaw=yaw->valuedouble;lab.input.battery=bat->valuedouble;lab.input.line=cJSON_IsTrue(line);
  for(int i=0;i<4;i++)lab.input.gain[i]=cJSON_GetArrayItem(gain,i)->valuedouble;
  lab.tick(esp_timer_get_time());message="Virtual inputs updated";return true;
 }
 if(action=="text"){
  auto* t=cJSON_GetObjectItem(o,"text");if(!cJSON_IsString(t)||strlen(t->valuestring)>240){message="Text limit 240 bytes";return false;}
  lab.expression="(^_^)";message="Text received for lab only; Xiaozhi conversation is not integrated. No motion triggered.";return true;
 }
 message="Unknown lab action";return false;
}
