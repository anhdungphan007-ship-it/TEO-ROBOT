package vn.teorobot.phone;
import org.junit.Test;import static org.junit.Assert.*;import org.json.*;import java.util.*;import java.util.concurrent.atomic.AtomicInteger;
public class RobotSafetyTest {
 @Test public void naturalVietnameseAndDefaultLimits(){
  String[][] examples={{"Tèo ơi, tiến lên.","forward"},{"Tèo, lùi lại một chút.","backward"},{"Tèo, quay sang trái.","left"},{"Tèo, quay sang phải.","right"},{"Tèo ơi đi tới","forward"}};
  for(String[] pair:examples){RobotIntent i=RobotIntent.parse(pair[0]);assertNotNull(pair[0],i);assertEquals(pair[1],i.direction);assertEquals(200,i.duration);}
  assertEquals(2000,RobotIntent.parse("Tèo tiến lên 2 giây").duration);
  assertEquals(200,RobotIntent.parse("Tèo quay trái 3 giây").duration);
  assertEquals("stop",RobotIntent.parse("Tèo, dừng ngay").action);
  for(String q:new String[]{"Tèo, xe đang hoạt động không?","Tèo kiểm tra kết nối robot","Tèo kiểm tra trạng thái motor"})assertEquals("status",RobotIntent.parse(q).action);
 }
 @Test public void ordinaryConversationNegationsAndAmbiguityNeverMove(){
  for(String text:new String[]{"đừng có tiến lên","không tiến lên","nếu tiến lên thì sao","ví dụ tiến lên","tiến rồi lùi","tiến và quay trái","tiến hoặc lùi","tại sao motor tiến","tôi muốn biết cách quay trái","chào Tèo","tiến lên 4 giây","tiến lên 99999999999999999999 giây","Tèo ơi","Tèo có thể tiến lên không"})assertNull(text,RobotIntent.parse(text));
 }
 @Test public void privateAddressNormalization(){
  assertEquals("http://192.168.4.1",RobotAddress.normalize("192.168.4.1/"));assertEquals("http://10.0.0.7:8080",RobotAddress.normalize("http://10.0.0.7:8080/"));
  for(String bad:new String[]{"https://192.168.1.1","http://8.8.8.8","192.168.1.999","192.168.1.2/path","192.168.1.2?token=x","user@192.168.1.2","192.168.1.2:0","192.168.1.2#x","127.0.0.1"})try{RobotAddress.normalize(bad);fail(bad);}catch(IllegalArgumentException expected){}
 }
 @Test public void vadEndsOnlyAfterSpeechAndSilence(){
  VoiceGate v=new VoiceGate();short[] silence=new short[960],speech=new short[960];Arrays.fill(speech,(short)1500);
  for(int i=0;i<50;i++)assertFalse(v.accept(silence));assertFalse(v.heardSpeech());
  for(int i=0;i<10;i++)assertFalse(v.accept(speech));assertTrue(v.heardSpeech());
  for(int i=0;i<11;i++)assertFalse(v.accept(silence));assertTrue(v.accept(silence));assertFalse(v.accept(silence));
 }
 private static JSONObject call(int id,String name,JSONObject args)throws Exception{return new JSONObject().put("jsonrpc","2.0").put("id",id).put("method","tools/call").put("params",new JSONObject().put("name",name).put("arguments",args));}
 @Test public void mcpGatesMotionAndReplaysActualResultWithoutRepeating()throws Exception{
  AtomicInteger runs=new AtomicInteger();List<RobotIntent> commands=new ArrayList<>();List<JSONObject> responses=new ArrayList<>();
  RobotTools tools=new RobotTools((cmd,done)->{runs.incrementAndGet();commands.add(cmd);done.accept(RobotLink.result(true,"ESP32 ACK"));});
  tools.handle(new JSONObject("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\"}"),responses::add);assertTrue(tools.initialized);assertEquals("2024-11-05",responses.get(0).getJSONObject("result").getString("protocolVersion"));
  JSONObject move=new JSONObject().put("direction","forward").put("duration_ms",2000);
  tools.handle(call(2,"self.vehicle.move",move),responses::add);assertEquals(0,runs.get());assertTrue(responses.get(1).getJSONObject("result").getBoolean("isError"));
  tools.beginTurn();tools.userText("Tèo ơi tiến lên 2 giây");tools.handle(call(3,"self.vehicle.move",move),responses::add);assertEquals(1,runs.get());assertEquals(2000,commands.get(0).duration);
  tools.handle(call(3,"self.vehicle.move",move),responses::add);assertEquals(1,runs.get());
  tools.handle(call(4,"self.vehicle.move",move),responses::add);assertEquals(1,runs.get());
  tools.endTurn();tools.handle(call(5,"self.vehicle.stop",new JSONObject()),responses::add);assertEquals("stop",commands.get(1).action);
 }
 @Test public void toolCannotExceedConsentOrWriteGpio()throws Exception{
  List<RobotIntent> commands=new ArrayList<>();RobotTools tools=new RobotTools((c,r)->{commands.add(c);r.accept(RobotLink.result(false,"Motor đang khóa"));});List<JSONObject> replies=new ArrayList<>();
  tools.beginTurn();tools.userText("Tèo tiến lên");tools.handle(call(1,"self.vehicle.move",new JSONObject().put("direction","forward").put("duration_ms",3000)),replies::add);assertEquals(200,commands.get(0).duration);assertTrue(replies.get(0).getJSONObject("result").getBoolean("isError"));
  tools.beginTurn();tools.userText("Tèo quay trái 3 giây");tools.handle(call(2,"self.vehicle.move",new JSONObject().put("direction","left").put("duration_ms",3000)),replies::add);assertEquals(200,commands.get(1).duration);
  tools.beginTurn();tools.userText("Tèo tiến lên");tools.handle(call(3,"self.vehicle.move",new JSONObject().put("direction","forward").put("gpio",42)),replies::add);assertEquals(2,commands.size());
  tools.handle(call(4,"self.vehicle.arm",new JSONObject()),replies::add);assertEquals(2,commands.size());
  tools.handle(call(5,"self.vehicle.move",new JSONObject().put("direction","forward").put("duration_ms",200.5)),replies::add);assertEquals(2,commands.size());
 }
}
