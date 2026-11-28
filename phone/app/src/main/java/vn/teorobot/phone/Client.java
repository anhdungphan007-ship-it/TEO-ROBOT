package vn.teorobot.phone;
import okhttp3.*;import okio.ByteString;import org.json.*;
import android.os.*;import java.util.concurrent.*;
final class Client {
 interface Events {void status(String s);void text(String who,String text);void ready(boolean yes);void activation(String message);}
 private final Events events;private final RobotLink robot;private RobotTools tools;
 private volatile boolean continuous=false,userRunning=false,quarantine=false;private boolean fallbackUsed=false;
 void continuous(boolean enabled){continuous=enabled;}
 private final OkHttpClient http=new OkHttpClient.Builder().connectTimeout(15,TimeUnit.SECONDS).readTimeout(30,TimeUnit.SECONDS).pingInterval(20,TimeUnit.SECONDS).followRedirects(false).followSslRedirects(false).build();
 private final Handler ui=new Handler(Looper.getMainLooper());
 private final ExecutorService worker=Executors.newSingleThreadExecutor();
 private volatile int generation=0;private volatile boolean ready=false,listening=false;
 private volatile WebSocket socket;private volatile AudioEngine audio;private String session="";private int turn=0;private final Object sendLock=new Object();
 Client(Events events,RobotLink robot){this.events=events;this.robot=robot;tools=new RobotTools(robot::execute);}
 private void post(int g,Runnable r){ui.post(()->{if(g==generation)r.run();});}
 private void fail(int g,String message){post(g,()->{disconnect();events.status(message);});}
 synchronized void disconnect(){boolean wasConnected=ready||socket!=null;userRunning=false;tools.endTurn();if(wasConnected)robot.stop(r->{});generation++;ready=false;listening=false;WebSocket w=socket;socket=null;if(w!=null)w.close(1000,"user_stop");AudioEngine a=audio;audio=null;if(a!=null)a.close();events.ready(false);}
 void connect(String url,String token,String device,String client){
  Protocol.secureUrl(url,"wss");disconnect();tools=new RobotTools(robot::execute);int g=generation;events.status("Đang kết nối máy chủ Tiểu Trí…");
  Request.Builder b=new Request.Builder().url(url).header("Protocol-Version","1").header("Device-Id",device).header("Client-Id",client);
  if(!token.isEmpty())b.header("Authorization",token.startsWith("Bearer ")?token:"Bearer "+token);
  socket=http.newWebSocket(b.build(),new WebSocketListener(){
   @Override public void onOpen(WebSocket w,Response response){if(g!=generation){w.close(1000,"stale");return;}w.send(Protocol.hello());ui.postDelayed(()->{if(g==generation&&!ready)fail(g,"Máy chủ không phản hồi hello trong 15 giây");},15000);}
   @Override public void onMessage(WebSocket w,String text){if(g!=generation)return;if(text.length()>32768){fail(g,"Phản hồi máy chủ quá lớn");return;}try{
    JSONObject j=new JSONObject(text);String type=j.optString("type");
    if("hello".equals(type)){
     if(ready)throw new JSONException("Duplicate hello");int rate=Protocol.rate(j);String nextSession=j.optString("session_id");if(nextSession.isEmpty())throw new JSONException("Missing session");
     AudioEngine a=new AudioEngine(rate,s->fail(g,s));synchronized(Client.this){if(g!=generation){a.close();return;}audio=a;session=nextSession;ready=true;}post(g,()->{events.ready(true);events.status("Đã kết nối Tiểu Trí; MCP đã quảng bá. Bấm Nói để bắt đầu, VAD tự gửi khi ngừng nói.");});
    }else if("stt".equals(type)){post(g,()->{String spoken=j.optString("text");events.text("Mày",spoken);if(userRunning)tools.userText(spoken);if(userRunning&&!tools.initialized&&RobotIntent.parse(spoken)!=null)fallback(spoken,g);});}
    else if("tts".equals(type)){if(quarantine)return;
     String state=j.optString("state");if("start".equals(state)){listening=false;AudioEngine a=audio;if(a!=null)a.stopRecording();post(g,()->events.status("Tiểu Trí đang trả lời…"));}
     if("sentence_start".equals(state))post(g,()->events.text("Tiểu Trí",j.optString("text")));
     if("stop".equals(state))post(g,()->{events.status("Đã nhận câu trả lời; đang chờ loa phát xong…");AudioEngine a=audio;if(a!=null)a.afterPlayback(()->post(g,Client.this::resumeAuto));});
    }else if("llm".equals(type)){post(g,()->events.status("Biểu cảm AI: "+j.optString("emotion","neutral")));}
    else if("mcp".equals(type)){JSONObject payload=j.optJSONObject("payload");if(payload==null&&j.opt("payload") instanceof String)payload=new JSONObject(j.getString("payload"));final JSONObject rpc=payload;if(rpc!=null)post(g,()->{tools.handle(rpc,response->replyMcp(response,g));if(tools.initialized)events.status("MCP Tiểu Trí đã bắt tay; công cụ robot sẵn sàng");});}
    else if("iot".equals(type)){post(g,()->events.status("Lệnh IoT cũ không được thực thi; dùng MCP robot"));}
    else if("alert".equals(type)||"error".equals(type)){post(g,()->events.text("Máy chủ",j.optString("message",j.optString("text","Thông báo từ máy chủ"))));}
   }catch(Exception e){fail(g,"Không xử lý được giao thức/âm thanh máy chủ");}}
   @Override public void onMessage(WebSocket w,ByteString bytes){if(g!=generation||!ready||quarantine)return;if(bytes.size()>4096){fail(g,"Gói âm thanh quá lớn");return;}AudioEngine a=audio;if(a!=null)a.enqueue(bytes.toByteArray());}
   @Override public void onFailure(WebSocket w,Throwable t,Response r){fail(g,r==null?"Mất kết nối. Kiểm tra Internet/địa chỉ máy chủ.":"Máy chủ từ chối kết nối (HTTP "+r.code()+"). Kiểm tra ghép thiết bị/token.");}
   @Override public void onClosed(WebSocket w,int code,String reason){fail(g,"Kết nối đã đóng ("+code+"). Không tự bật lại mic.");}
  });
 }
 boolean listening(){return listening;}
 void start(){
  if(!ready||audio==null||socket==null)throw new IllegalStateException("Chưa kết nối Tiểu Trí");
  userRunning=true;quarantine=false;tools.beginTurn();fallbackUsed=false;int g=generation;WebSocket w=socket;try{w.send(Protocol.abort(session));audio.silence();if(!w.send(Protocol.listen(session,"start",null)))throw new IllegalStateException();listening=true;final int thisTurn=++turn;
   audio.startRecording(packet->{synchronized(sendLock){if(g!=generation||!listening)return;if(w.queueSize()>131072||!w.send(ByteString.of(packet)))fail(g,"Đường truyền audio bị nghẽn; mic đã dừng");}},()->post(g,()->{if(listening&&thisTurn==turn)stop();}));events.status("Đang nghe bằng mic điện thoại… VAD tự gửi khi ngừng nói; có thể bấm Gửi.");
   ui.postDelayed(()->{if(g==generation&&listening&&thisTurn==turn)stop();},30000);
  }catch(Exception e){listening=false;AudioEngine a=audio;if(a!=null)a.stopRecording();throw new IllegalStateException("Không bắt đầu được mic/phiên nói");}
 }
 void stop(){synchronized(sendLock){turn++;listening=false;AudioEngine a=audio;if(a!=null)a.stopRecording();try{WebSocket w=socket;if(w!=null&&ready)w.send(Protocol.listen(session,"stop",null));events.status("Đã gửi câu nói; đang chờ AI…");}catch(Exception ignored){}}}
 void interrupt(){userRunning=false;tools.endTurn();stop();try{if(socket!=null&&ready)socket.send(Protocol.abort(session));}catch(Exception ignored){}AudioEngine a=audio;if(a!=null)a.silence();events.status("Đã dừng mic và phát tiếng");}
 void text(String text){if(!ready||socket==null)throw new IllegalStateException("Chưa kết nối Tiểu Trí");if(text.trim().isEmpty()||text.length()>500)throw new IllegalArgumentException("Nhập 1–500 ký tự");interrupt();userRunning=true;tools.beginTurn();fallbackUsed=false;tools.userText(text.trim());if(!tools.initialized&&RobotIntent.parse(text.trim())!=null){fallback(text.trim(),generation);return;}try{socket.send(Protocol.listen(session,"detect",text.trim()));events.text("Mày",text.trim());events.status("Đã gửi văn bản; đang chờ AI…");}catch(JSONException e){throw new IllegalStateException(e);}}
 private void resumeAuto(){if(ready&&continuous&&userRunning&&!listening){ui.postDelayed(()->{if(ready&&continuous&&userRunning&&!listening)try{start();}catch(Exception e){userRunning=false;events.status("Không tự mở lại được mic; bấm Nói để tiếp tục");}},250);}else events.status("Đã trả lời xong. Bấm Nói để tiếp tục.");}
 private void replyMcp(JSONObject response,int g){if(g!=generation||!ready||socket==null)return;try{socket.send(new JSONObject().put("session_id",session).put("type","mcp").put("payload",response).toString());}catch(JSONException e){events.status("Không gửi được kết quả MCP");}}
 private void fallback(String spoken,int g){
  RobotIntent command=RobotIntent.parse(spoken);if(command==null||fallbackUsed||!userRunning)return;fallbackUsed=true;tools.endTurn();quarantine=true;listening=false;AudioEngine a=audio;if(a!=null){a.stopRecording();a.silence();}
  try{if(socket!=null)socket.send(Protocol.abort(session));}catch(Exception ignored){}
  robot.execute(command,result->post(g,()->{events.text("ESP32",result.optString("message"));
   ui.postDelayed(()->{if(g!=generation||!ready||socket==null||!userRunning)return;quarantine=false;try{
    String actual="Kết quả công cụ robot từ ESP32: "+result.toString()+". Hãy thông báo ngắn gọn bằng tiếng Việt đúng kết quả này; không gọi lại công cụ và không khẳng định xe đã di chuyển nếu chỉ có xác nhận nhận lệnh.";
    socket.send(Protocol.listen(session,"detect",actual));
   }catch(Exception e){events.status("Đã nhận kết quả ESP32 nhưng không gửi được cho AI");}},200);
  }));
 }
 void discover(String ota,String device,String client,java.util.function.BiConsumer<String,String> result){
  Protocol.secureUrl(ota,"https");int g=generation;events.status("Đang lấy cấu hình/kiểm tra ghép thiết bị…");
  worker.execute(()->{try{
   JSONObject data=new JSONObject().put("version",2).put("language","vi-VN").put("mac_address",device).put("uuid",client).put("chip_model_name","android-virtual").put("application",new JSONObject().put("name","teo-phone").put("version","0.3.1")).put("board",new JSONObject().put("type","android-virtual").put("name","teo-phone"));
   Request q=new Request.Builder().url(ota).header("Device-Id",device).header("Client-Id",client).header("Activation-Version","1").header("Accept-Language","vi-VN").header("User-Agent","teo-phone/0.3.1").post(RequestBody.create(data.toString(),MediaType.get("application/json"))).build();
   try(Response r=http.newCall(q).execute()){
    if(!r.isSuccessful()||r.body()==null)throw new Exception();okio.BufferedSource source=r.body().source();source.request(65537);if(source.buffer().size()>65536)throw new Exception();String body=source.buffer().readUtf8();JSONObject j=new JSONObject(body);
    JSONObject activation=j.optJSONObject("activation");if(activation!=null){String msg=activation.optString("message")+"\nMã ghép: "+activation.optString("code","chưa có")+"\nDevice ID ảo: "+device;post(g,()->events.activation(msg));}
    JSONObject ws=j.optJSONObject("websocket");if(ws!=null){String url=Protocol.secureUrl(ws.optString("url"),"wss"),token=ws.optString("token");post(g,()->{result.accept(url,token);events.status("Đã nhận cấu hình WebSocket. Nếu chưa ghép, nhập mã trong tài khoản Tiểu Trí rồi thử lại.");});}
    else if(activation==null)post(g,()->events.status("Máy chủ không cấp WebSocket cho client Android ảo. Cần endpoint/token của máy chủ hỗ trợ."));
   }
  }catch(Exception e){post(g,()->events.status("Không lấy được cấu hình. Kiểm tra Internet/OTA URL; máy chủ có thể không hỗ trợ client ảo."));}});
 }
 void destroy(){disconnect();worker.shutdownNow();http.dispatcher().cancelAll();http.connectionPool().evictAll();}
}
