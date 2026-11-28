package vn.teorobot.phone;
import org.junit.Test;
import static org.junit.Assert.*;
public class VehicleControlTest {
 @Test public void vietnameseCommands(){
  assertEquals("forward",VehicleControl.parse("Tèo ơi, tiến lên!"));
  assertEquals("backward",VehicleControl.parse("LÙI LẠI"));
  assertEquals("left",VehicleControl.parse("Tèo quay trái"));
  assertEquals("right",VehicleControl.parse("quay phai"));
  assertEquals("stop",VehicleControl.parse("Dừng xe"));
  assertEquals("on",VehicleControl.parse("bật đèn"));
  assertEquals("off",VehicleControl.parse("tắt đèn"));
 }
 @Test public void rejectsAmbiguousOrNegativeSpeech(){
  for(String s:new String[]{"đừng tiến", "không bật đèn", "tiến rồi lùi", "đèn", "bật đèn trong phòng", "tiến 10 giây", "", "Tèo ơi"})assertNull(s,VehicleControl.parse(s));
 }
 @Test public void onlyDirectPrivateIpv4(){
  assertEquals("http://192.168.1.20/api/vehicle",VehicleControl.endpoint("http://192.168.1.20/"));
  assertEquals("http://10.0.0.2:8080/api/vehicle",VehicleControl.endpoint("http://10.0.0.2:8080"));
  assertEquals("http://172.16.0.2/api/vehicle",VehicleControl.endpoint("http://172.16.0.2"));
  for(String s:new String[]{"http://8.8.8.8", "http://172.15.0.1", "http://192.168.1.999", "http://localhost", "http://192.168.1.2.evil.com", "http://user@192.168.1.2", "http://192.168.1.2/path", "http://192.168.1.2?q=1", "http://192.168.1.2#token", "http://192.168.1.2:99999", "https://192.168.1.2"}){
   try{VehicleControl.endpoint(s);fail(s);}catch(IllegalArgumentException expected){}
  }
 }
}
