package vn.teorobot.phone;
import android.os.*;
import okhttp3.*;
import okio.BufferedSink;
import org.json.*;
import java.io.IOException;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.*;

/** Shared LAN transport. Credentials never go to Xiaozhi or into URLs/logs. */
final class RobotLink {
 interface Events {void robotState(JSONObject state);void robotMessage(String message);}
 private final Events events;private final Handler ui=new Handler(Looper.getMainLooper());
 private final OkHttpClient http=new OkHttpClient.Builder().connectTimeout(2,TimeUnit.SECONDS).readTimeout(3,TimeUnit.SECONDS).callTimeout(4,TimeUnit.SECONDS).followRedirects(false).followSslRedirects(false).build();
 private final ScheduledExecutorService clock=Executors.newSingleThreadScheduledExecutor();
 private final String session=UUID.randomUUID().toString();private final AtomicInteger sequence=new AtomicInteger();
 private volatile String base="",token="";private volatile int configEpoch=0,motionEpoch=0;
 private volatile boolean active=true,closed=false,updating=false;private ScheduledFuture<?> beat,deadline;
 private volatile JSONObject state=new JSONObject();
 RobotLink(Events e){events=e;}
 static JSONObject object(){return new JSONObject();}
 static JSONObject result(boolean ok,String message){try{return new JSONObject().put("ok",ok).put("message",message);}catch(JSONException e){throw new IllegalStateException(e);}}
 private static JSONObject put(JSONObject o,String key,Object value){try{return o.put(key,value);}catch(JSONException e){throw new IllegalArgumentException(e);}}
 void configure(String address,String key){
  String b=address.trim().isEmpty()?"":RobotAddress.normalize(address),t=key.trim();
  if(!t.isEmpty()&&!t.matches("[0-9a-fA-F]{32}"))throw new IllegalArgumentException("Token Dashboard phải gồm 32 ký tự hex");
  if(b.equals(base)&&t.equals(token))return;
  release();configEpoch++;base=b;token=t;state=object();
 }
 JSONObject state(){return state;}
 String address(){return base;}
 boolean isUpdating(){return updating;}
 boolean configured(){return !base.isEmpty()&&!token.isEmpty();}
 private void deliver(Consumer<JSONObject> callback,JSONObject data){ui.post(()->{if(!closed)callback.accept(data);});}
 private void request(String path,JSONObject body,Consumer<JSONObject> callback){
  if(!configured()){deliver(callback,result(false,"Chưa cấu hình IP/token Dashboard ESP32"));return;}
  final int g=configEpoch;String address=base,key=token;
  Request.Builder b=new Request.Builder().url(address+path).header("X-TEO-Token",key);
  if(body!=null)b.post(RequestBody.create(body.toString(),MediaType.get("application/json")));
  http.newCall(b.build()).enqueue(new Callback(){
   public void onFailure(Call c,IOException e){JSONObject r=result(false,e instanceof java.io.InterruptedIOException?"Hết thời gian chờ ESP32 (timeout)":"Mất kết nối ESP32; kiểm tra Wi-Fi và IP");deliver(callback,g==configEpoch?r:result(false,"Cấu hình đã thay đổi; lệnh bị hủy"));}
   public void onResponse(Call c,Response response){try(Response r=response){
    if(g!=configEpoch){deliver(callback,result(false,"Cấu hình đã thay đổi; lệnh bị hủy"));return;}
    if(r.code()==401){deliver(callback,put(result(false,"401: Token Dashboard thiếu hoặc không đúng; nhập lại token"),"http_status",401));return;}
    if(!r.isSuccessful()||r.body()==null){deliver(callback,result(false,"ESP32 trả lỗi HTTP "+r.code()));return;}
    okio.BufferedSource src=r.body().source();src.request(65537);if(src.buffer().size()>65536)throw new IOException();
    JSONObject data=new JSONObject(src.buffer().readUtf8());
    if(path.equals("/api/mcp")){
     JSONObject payload=data.optJSONObject("result");if(payload==null)throw new IOException();
     JSONArray content=payload.optJSONArray("content");String message=content!=null&&content.length()>0?content.getJSONObject(0).optString("text"):"ESP32 đã trả kết quả";
     data=result(!payload.optBoolean("isError",true),message);
    }else if(body==null){data=put(put(result(true,"Đã kết nối ESP32"),"data",data),"http_status",r.code());}
    deliver(callback,data);
   }catch(Exception e){deliver(callback,result(false,"Phản hồi ESP32 không đúng giao thức Tèo"));}}
  });
 }
 private JSONObject command(JSONObject data){put(data,"session",session);return put(data,"sequence",sequence.incrementAndGet());}
 private void send(JSONObject data,boolean voice,Consumer<JSONObject> callback){
  command(data);
  if(!voice){request("/api/vehicle",data,callback);return;}
  JSONObject params=put(put(object(),"name","self.vehicle.command"),"arguments",data);
  request("/api/mcp",put(put(put(put(object(),"jsonrpc","2.0"),"id",sequence.get()),"method","tools/call"),"params",params),callback);
 }
 void check(Consumer<JSONObject> cb){request("/api/status",null,r->{if(r.optBoolean("ok")){JSONObject s=r.optJSONObject("data");state=s;events.robotState(s);}if(!r.optBoolean("ok"))events.robotMessage(r.optString("message"));cb.accept(r);});}
 void status(Consumer<JSONObject> cb){request("/api/vehicle",null,r->{if(r.optBoolean("ok")){JSONObject s=r.optJSONObject("data");events.robotState(put(object(),"vehicle",s));String msg=(s.optBoolean("armed")?"Motor đã mở khóa":"Motor đang khóa, cần mở khóa trước")+"; PWM sau/trước "+s.optInt("rear_pwm")+"/"+s.optInt("front_pwm")+"; "+s.optString("reason");put(r,"message",msg);}cb.accept(r);});}
 private synchronized void cancelMotion(){motionEpoch++;if(beat!=null)beat.cancel(false);if(deadline!=null)deadline.cancel(false);beat=deadline=null;}
 void move(String direction,int duration,boolean voice,Consumer<JSONObject> cb){
  if(!active||updating){deliver(cb,result(false,"Điều khiển đang tạm khóa hoặc đang OTA"));return;}
  if(!Arrays.asList("forward","backward","left","right").contains(direction)||duration<1||duration>3000){deliver(cb,result(false,"Hướng/thời lượng không hợp lệ"));return;}
  int rear=direction.equals("forward")?1:direction.equals("backward")?-1:0;
  int front=direction.equals("left")?-1:direction.equals("right")?1:0;
  final int ms=front==0?duration:Math.min(200,duration);
  cancelMotion();final int g=motionEpoch;
  JSONObject data=put(put(put(put(object(),"action","drive"),"rear",rear),"front",front),"duration_ms",ms);
  send(data,voice,r->{
   if(g!=motionEpoch||!active||updating){cb.accept(result(false,"Lệnh đã được thả/dừng hoặc thay thế"));return;}
   if(r.optBoolean("ok")){
    put(r,"message","ESP32 đã nhận lệnh "+direction+", tối đa "+ms+" ms; chưa có cảm biến xác nhận chuyển động");
    synchronized(RobotLink.this){if(g!=motionEpoch)return;
     if(ms>400)beat=clock.scheduleAtFixedRate(()->{if(g!=motionEpoch)return;send(put(object(),"action","heartbeat"),voice,h->{if(g==motionEpoch&&!h.optBoolean("ok"))stop(x->{});});},100,120,TimeUnit.MILLISECONDS);
     deadline=clock.schedule(()->{if(g==motionEpoch){cancelMotion();send(put(object(),"action","disconnect"),voice,x->{});}},ms,TimeUnit.MILLISECONDS);
    }
   }else cancelMotion();
   events.robotMessage(r.optString("message"));cb.accept(r);
  });
 }
 void release(){cancelMotion();if(configured())send(put(object(),"action","release"),false,r->{});}
 void stop(Consumer<JSONObject> cb){cancelMotion();http.dispatcher().cancelAll();send(put(object(),"action","stop"),false,r->{events.robotMessage(r.optString("message"));cb.accept(r);});}
 void light(boolean on,boolean voice,Consumer<JSONObject> cb){if(updating){deliver(cb,result(false,"Đang OTA; đèn khóa"));return;}send(put(put(put(put(put(object(),"action","light"),"enabled",on),"brightness",30),"group",0),"blink",false),voice,cb);}
 void speed(int percent,Consumer<JSONObject> cb){
  if(percent<10||percent>50){deliver(cb,result(false,"Tốc độ trong giới hạn 10–50%"));return;}
  request("/api/vehicle",null,r->{if(!r.optBoolean("ok")){cb.accept(r);return;}try{
   JSONObject config=r.getJSONObject("data").getJSONObject("config");
   // This manual-only setting deliberately disarms; user must re-arm on Dashboard.
   config.put("action","config").put("rear_speed",percent).put("front_ms",Math.min(200,config.optInt("front_ms",200)));
   config.put("light_gpio0",config.optInt("light_gpio0",-1)).put("light_gpio1",config.optInt("light_gpio1",-1));
   cancelMotion();send(config,false,cb);
  }catch(Exception e){cb.accept(result(false,"Không đọc được cấu hình motor"));}});
 }
 void execute(RobotIntent intent,Consumer<JSONObject> cb){
  if(intent==null){deliver(cb,result(false,"Câu nói chưa rõ; không chạy motor"));return;}
  switch(intent.action){case "move":move(intent.direction,intent.duration,true,cb);break;case "stop":stop(cb);break;case "status":status(cb);break;case "light":light(intent.direction.equals("on"),true,cb);break;default:deliver(cb,result(false,"Lệnh không hỗ trợ"));}
 }
 void resume(){active=true;}
 void suspend(){if(!active)return;active=false;stop(r->{});}
 void close(){suspend();closed=true;clock.shutdownNow();http.connectionPool().evictAll();}
 void upload(JSONObject manifest,byte[] image,IntConsumer progress,Consumer<JSONObject> cb){
  if(!active||!configured()){deliver(cb,result(false,"Chưa kết nối ESP32"));return;}
  updating=true;stop(stopped->{if(!stopped.optBoolean("ok")){updating=false;cb.accept(stopped);return;}
   final String address=base,key=token;final int g=configEpoch;
   RequestBody body=new RequestBody(){public MediaType contentType(){return MediaType.get("application/octet-stream");}public long contentLength(){return image.length;}public void writeTo(BufferedSink sink)throws IOException{for(int offset=0;offset<image.length;offset+=4096){if(g!=configEpoch||closed||!active)throw new IOException("Canceled");int n=Math.min(4096,image.length-offset);sink.write(image,offset,n);final int p=(offset+n)*100/image.length;ui.post(()->progress.accept(p));}}};
   Request.Builder b=new Request.Builder().url(address+"/api/ota").header("X-TEO-Token",key).header("X-Board",manifest.optString("board")).header("X-Version",manifest.optString("version")).header("X-SHA256",manifest.optString("sha256")).header("X-Signature",manifest.optString("signature")).post(body);
   http.newBuilder().readTimeout(60,TimeUnit.SECONDS).callTimeout(120,TimeUnit.SECONDS).build().newCall(b.build()).enqueue(new Callback(){
    public void onFailure(Call c,IOException e){updating=false;deliver(cb,result(false,"Mất kết nối khi OTA; kiểm tra phiên bản robot trước khi thử lại"));}
    public void onResponse(Call c,Response response){try(Response r=response){updating=false;if(!r.isSuccessful()){deliver(cb,result(false,r.code()==401?"401: Token Dashboard không đúng":"OTA bị từ chối HTTP "+r.code()+"; kiểm tra chữ ký/phiên bản/trạng thái khởi động"));return;}deliver(cb,result(true,"ESP32 đã xác minh và ghi OTA; đang khởi động lại"));} }
   });
  });
 }
}
