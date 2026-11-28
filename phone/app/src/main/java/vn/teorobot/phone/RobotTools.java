package vn.teorobot.phone;
import org.json.*;
import java.util.*;
import java.util.function.Consumer;

/** Xiaozhi WebSocket MCP JSON-RPC 2024-11-05, using the upstream envelope. */
final class RobotTools {
 interface Executor {void run(RobotIntent command,Consumer<JSONObject> result);}
 private final Executor executor;private final LinkedHashMap<String,JSONObject> completed=new LinkedHashMap<>();
 private final Set<String> pending=new HashSet<>();private String utterance="";private boolean motionUsed=false,turnOpen=false;
 boolean initialized=false;
 RobotTools(Executor executor){this.executor=executor;}
 void beginTurn(){utterance="";motionUsed=false;turnOpen=true;}
 void userText(String text){utterance=text==null?"":text;}
 void endTurn(){turnOpen=false;utterance="";}
 static JSONObject reply(Object id,JSONObject result)throws JSONException{return new JSONObject().put("jsonrpc","2.0").put("id",id).put("result",result);}
 static JSONObject error(Object id,int code,String text)throws JSONException{return new JSONObject().put("jsonrpc","2.0").put("id",id).put("error",new JSONObject().put("code",code).put("message",text));}
 static JSONObject toolResult(JSONObject actual)throws JSONException{return new JSONObject().put("isError",!actual.optBoolean("ok",false)).put("content",new JSONArray().put(new JSONObject().put("type","text").put("text",actual.toString())));}
 static JSONArray tools()throws JSONException{
  return new JSONArray("["+
   "{\"name\":\"self.vehicle.move\",\"description\":\"Điều khiển xe Tèo khi người dùng ra lệnh rõ ràng. Motor sau tiến/lùi; motor trước quay theo xung tối đa 200 ms. Không dùng khi nói chuyện giả định/phủ định. Mặc định duration_ms=200; tối đa 3000 ms. ESP32 phải đã được người dùng mở khóa. Chỉ nói đã nhận lệnh sau kết quả ok=true, không khẳng định quãng đường/góc.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"direction\":{\"type\":\"string\",\"enum\":[\"forward\",\"backward\",\"left\",\"right\"]},\"duration_ms\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":3000,\"default\":200}},\"required\":[\"direction\"],\"additionalProperties\":false}},"+
   "{\"name\":\"self.vehicle.stop\",\"description\":\"Dừng ngay và khóa motor Tèo. Ưu tiên cao nhất. Sau STOP phải mở khóa thủ công.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}},"+
   "{\"name\":\"self.vehicle.status\",\"description\":\"Kiểm tra kết nối robot và trạng thái motor thật từ ESP32; không di chuyển.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}},"+
   "{\"name\":\"self.vehicle.light\",\"description\":\"Bật/tắt đèn Tèo chỉ khi người dùng yêu cầu và phần cứng đèn đã được mở khóa.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"enabled\":{\"type\":\"boolean\"}},\"required\":[\"enabled\"],\"additionalProperties\":false}}]");
 }
 void handle(JSONObject request,Consumer<JSONObject> answer){
  Object id=request.opt("id");if(id==null||id==JSONObject.NULL)return;
  try{
   if(!(id instanceof String||id instanceof Number)||String.valueOf(id).length()>128){answer.accept(error(JSONObject.NULL,-32600,"Invalid request id"));return;}
   String key=id.getClass().getName()+":"+id;
   if(completed.containsKey(key)){answer.accept(completed.get(key));return;}
   if(pending.contains(key))return;
   String method=request.optString("method");
   if(!"2.0".equals(request.optString("jsonrpc"))){answer.accept(error(id,-32600,"Invalid JSON-RPC version"));return;}
   if(method.equals("initialize")){initialized=true;answer.accept(reply(id,new JSONObject().put("protocolVersion","2024-11-05").put("capabilities",new JSONObject().put("tools",new JSONObject())).put("serverInfo",new JSONObject().put("name","teo-phone-lan").put("version","0.3.1"))));return;}
   if(method.equals("tools/list")){answer.accept(reply(id,new JSONObject().put("tools",tools())));return;}
   if(!method.equals("tools/call")){answer.accept(error(id,-32601,"Method not found"));return;}
   JSONObject params=request.optJSONObject("params");if(params==null){answer.accept(error(id,-32602,"Missing tool params"));return;}
   String name=params.optString("name");JSONObject args=params.optJSONObject("arguments");if(args==null)args=new JSONObject();
   RobotIntent consent=RobotIntent.parse(utterance),command;
   if(name.equals("self.vehicle.stop")){if(args.length()!=0)throw new IllegalArgumentException("Không nhận tham số GPIO");command=new RobotIntent("stop","",0);}
   else if(name.equals("self.vehicle.status")){if(args.length()!=0)throw new IllegalArgumentException("Không nhận tham số GPIO");command=new RobotIntent("status","",0);}
   else if(name.equals("self.vehicle.move")){
    for(Iterator<String> it=args.keys();it.hasNext();){String k=it.next();if(!k.equals("direction")&&!k.equals("duration_ms"))throw new IllegalArgumentException("Tham số ngoài danh sách");}
    String d=args.getString("direction");Object raw=args.opt("duration_ms");int ms=raw==null?200:args.getInt("duration_ms");
    if(raw!=null&&(!(raw instanceof Number)||((Number)raw).doubleValue()!=ms)||ms<1||ms>3000)throw new IllegalArgumentException("Thời lượng không hợp lệ");
    if(!turnOpen||motionUsed||consent==null||!consent.action.equals("move")||!consent.direction.equals(d))throw new IllegalArgumentException("Chưa có yêu cầu di chuyển rõ ràng trong lượt nói hiện tại; không chạy motor");
    ms=Math.min(ms,consent.duration);command=new RobotIntent("move",d,(d.equals("left")||d.equals("right"))?Math.min(ms,200):ms);motionUsed=true;
   }else if(name.equals("self.vehicle.light")){
    if(args.length()!=1||!(args.opt("enabled") instanceof Boolean)||!turnOpen||consent==null||!consent.action.equals("light")||args.getBoolean("enabled")!=consent.direction.equals("on"))throw new IllegalArgumentException("Chưa có lệnh đèn rõ ràng");
    command=consent;
   }else throw new IllegalArgumentException("Không có công cụ này; AI không được arm/reset/config/GPIO");
   if(pending.size()>=8)throw new IllegalArgumentException("Đang có quá nhiều lệnh chờ");pending.add(key);
   executor.run(command,actual->{try{
    JSONObject response=reply(id,toolResult(actual));pending.remove(key);completed.put(key,response);
    while(completed.size()>64)completed.remove(completed.keySet().iterator().next());answer.accept(response);
   }catch(JSONException ignored){}});
  }catch(Exception e){try{JSONObject rejected=reply(id,toolResult(RobotLink.result(false,e.getMessage()==null?"Tham số công cụ không hợp lệ":e.getMessage())));completed.put(id.getClass().getName()+":"+id,rejected);while(completed.size()>64)completed.remove(completed.keySet().iterator().next());answer.accept(rejected);}catch(Exception ignored){}}
 }
}
