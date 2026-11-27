package vn.teorobot.phone;
import okhttp3.*;import okio.ByteString;import org.json.*;
import android.os.*;import java.util.concurrent.*;
final class Client {
 interface Events {void status(String s);void text(String who,String text);void ready(boolean yes);void activation(String message);}
 private final Events events;
 private final OkHttpClient http=new OkHttpClient.Builder().connectTimeout(15,TimeUnit.SECONDS).readTimeout(30,TimeUnit.SECONDS).pingInterval(20,TimeUnit.SECONDS).followRedirects(false).followSslRedirects(false).build();
 private final Handler ui=new Handler(Looper.getMainLooper());
 private final ExecutorService worker=Executors.newSingleThreadExecutor();
 private volatile int generation=0;private volatile boolean ready=false,listening=false;
 private volatile WebSocket socket;private volatile AudioEngine audio;private String session="";private int turn=0;private final Object sendLock=new Object();
 Client(Events events){this.events=events;}
 private void post(int g,Runnable r){ui.post(()->{if(g==generation)r.run();});}
 private void fail(int g,String message){post(g,()->{disconnect();events.status(message);});}
 synchronized void disconnect(){generation++;ready=false;listening=false;WebSocket w=socket;socket=null;if(w!=null)w.close(1000,"user_stop");AudioEngine a=audio;audio=null;if(a!=null)a.close();events.ready(false);}
 void connect(String url,String token,String device,String client){
  Protocol.secureUrl(url,"wss");disconnect();int g=generation;events.status("Đang kết nối máy chủ Tiểu Trí…");
  Request.Builder b=new Request.Builder().url(url).header("Protocol-Version","1").header("Device-Id",device).header("Client-Id",client);
  if(!token.isEmpty())b.header("Authorization",token.startsWith("Bearer ")?token:"Bearer "+token);
  socket=http.newWebSocket(b.build(),new WebSocketListener(){
   @Override public void onOpen(WebSocket w,Response response){if(g!=generation){w.close(1000,"stale");return;}w.send(Protocol.hello());ui.postDelayed(()->{if(g==generation&&!ready)fail(g,"Máy chủ không phản hồi hello trong 15 giây");},15000);}
   @Override public void onMessage(WebSocket w,String text){if(g!=generation)return;if(text.length()>32768){fail(g,"Phản hồi máy chủ quá lớn");return;}try{
    JSONObject j=new JSONObject(text);String type=j.optString("type");
    if("hello".equals(type)){
     if(ready)throw new JSONException("Duplicate hello");int rate=Protocol.rate(j);String nextSession=j.optString("session_id");if(nextSession.isEmpty())throw new JSONException("Missing session");
     AudioEngine a=new AudioEngine(rate,s->fail(g,s));synchronized(Client.this){if(g!=generation){a.close();return;}audio=a;session=nextSession;ready=true;}post(g,()->{events.ready(true);events.status("Đã bắt tay Tiểu Trí. Bấm Nói, nói xong bấm Gửi.");});
    }else if("stt".equals(type)){post(g,()->events.text("Mày",j.optString("text")));}
    else if("tts".equals(type)){
     String state=j.optString("state");if("start".equals(state)){listening=false;AudioEngine a=audio;if(a!=null)a.stopRecording();post(g,()->events.status("Tiểu Trí đang trả lời…"));}
     if("sentence_start".equals(state))post(g,()->events.text("Tiểu Trí",j.optString("text")));
     if("stop".equals(state))post(g,()->events.status("Đã nhận xong câu trả lời. Bấm Nói để tiếp tục."));
    }else if("llm".equals(type)){post(g,()->events.status("Biểu cảm AI: "+j.optString("emotion","neutral")));}
    else if("mcp".equals(type)||"iot".equals(type)){post(g,()->events.status("Đã bỏ qua lệnh thiết bị: ứng dụng chỉ hội thoại, không chạy motor."));}
    else if("alert".equals(type)||"error".equals(type)){post(g,()->events.text("Máy chủ",j.optString("message",j.optString("text","Thông báo từ máy chủ"))));}
   }catch(Exception e){fail(g,"Không xử lý được giao thức/âm thanh máy chủ");}}
   @Override public void onMessage(WebSocket w,ByteString bytes){if(g!=generation||!ready)return;if(bytes.size()>4096){fail(g,"Gói âm thanh quá lớn");return;}AudioEngine a=audio;if(a!=null)a.enqueue(bytes.toByteArray());}
   @Override public void onFailure(WebSocket w,Throwable t,Response r){fail(g,r==null?"Mất kết nối. Kiểm tra Internet/địa chỉ máy chủ.":"Máy chủ từ chối kết nối (HTTP "+r.code()+"). Kiểm tra ghép thiết bị/token.");}
   @Override public void onClosed(WebSocket w,int code,String reason){fail(g,"Kết nối đã đóng ("+code+"). Không tự bật lại mic.");}
  });
 }
 boolean listening(){return listening;}
 void start(){
  if(!ready||audio==null||socket==null)throw new IllegalStateException("Chưa kết nối Tiểu Trí");
  int g=generation;WebSocket w=socket;try{w.send(Protocol.abort(session));audio.silence();if(!w.send(Protocol.listen(session,"start",null)))throw new IllegalStateException();listening=true;final int thisTurn=++turn;
   audio.startRecording(packet->{synchronized(sendLock){if(g!=generation||!listening)return;if(w.queueSize()>131072||!w.send(ByteString.of(packet)))fail(g,"Đường truyền audio bị nghẽn; mic đã dừng");}});events.status("Đang nghe bằng mic điện thoại… Nói xong bấm Gửi.");
   ui.postDelayed(()->{if(g==generation&&listening&&thisTurn==turn)stop();},30000);
  }catch(Exception e){listening=false;AudioEngine a=audio;if(a!=null)a.stopRecording();throw new IllegalStateException("Không bắt đầu được mic/phiên nói");}
 }
 void stop(){synchronized(sendLock){turn++;listening=false;AudioEngine a=audio;if(a!=null)a.stopRecording();try{WebSocket w=socket;if(w!=null&&ready)w.send(Protocol.listen(session,"stop",null));events.status("Đã gửi câu nói; đang chờ AI…");}catch(Exception ignored){}}}
 void interrupt(){stop();try{if(socket!=null&&ready)socket.send(Protocol.abort(session));}catch(Exception ignored){}AudioEngine a=audio;if(a!=null)a.silence();events.status("Đã dừng mic và phát tiếng");}
 void text(String text){if(!ready||socket==null)throw new IllegalStateException("Chưa kết nối Tiểu Trí");if(text.trim().isEmpty()||text.length()>500)throw new IllegalArgumentException("Nhập 1–500 ký tự");interrupt();try{socket.send(Protocol.listen(session,"detect",text.trim()));events.text("Mày",text.trim());events.status("Đã gửi văn bản; đang chờ AI…");}catch(JSONException e){throw new IllegalStateException(e);}}
 void discover(String ota,String device,String client,java.util.function.BiConsumer<String,String> result){
  Protocol.secureUrl(ota,"https");int g=generation;events.status("Đang lấy cấu hình/kiểm tra ghép thiết bị…");
  worker.execute(()->{try{
   JSONObject data=new JSONObject().put("version",2).put("language","vi-VN").put("mac_address",device).put("uuid",client).put("chip_model_name","android-virtual").put("application",new JSONObject().put("name","teo-phone").put("version","0.1.0")).put("board",new JSONObject().put("type","android-virtual").put("name","teo-phone"));
   Request q=new Request.Builder().url(ota).header("Device-Id",device).header("Client-Id",client).header("Activation-Version","1").header("Accept-Language","vi-VN").header("User-Agent","teo-phone/0.1.0").post(RequestBody.create(data.toString(),MediaType.get("application/json"))).build();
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
